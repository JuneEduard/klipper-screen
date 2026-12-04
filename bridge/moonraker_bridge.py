#!/usr/bin/env python3
"""Moonraker -> shared-memory bridge for klipper-screen.

- Connects to Moonraker's Unix socket (JSON-RPC, ETX-terminated).
- Subscribes to the printer objects the UI needs.
- Publishes a fixed-size, versioned snapshot to /dev/shm/kscreen_state.
- Serves UI commands on /tmp/kscreen-control.sock.

The shared-memory layout must match src/state.h:
    <26i128s128s16s16s   (392 bytes)

No third-party packages are required (Python 3.13 stdlib only).
"""

import asyncio
import bisect
import json
import mmap
import os
import signal
import struct
import time

MOONRAKER_SOCK = os.environ.get(
    "MOONRAKER_SOCK",
    os.path.expanduser("~/printer_data/comms/moonraker.sock"))
CONTROL_SOCK = os.environ.get(
    "KSCREEN_CONTROL_SOCK", "/tmp/kscreen-control.sock")
SHM_PATH = os.environ.get("KSCREEN_SHM", "/dev/shm/kscreen_state")
GCODE_ROOT = os.environ.get(
    "KSCREEN_GCODE_ROOT", os.path.expanduser("~/printer_data/gcodes"))

SHM_FORMAT = ("<26i128s128s16s16si" + ("96s" * 8) + "i" + ("48s" * 8) +
              "i" + ("96s" * 5) + ("16s" * 5) + "i" + ("96s" * 5) +
              "ii" + ("i" * 81) + "ii")
SHM_SIZE = struct.calcsize(SHM_FORMAT)
MAGIC = 0x4B534352
VERSION = 6
ETX = b"\x03"

KLIPPY_STATES = {
    "ready": 1,
    "startup": 2,
    "error": 3,
    "shutdown": 4,
    "disconnected": 5,
}
PRINT_STATES = {
    "standby": 0,
    "printing": 1,
    "paused": 2,
    "complete": 3,
    "error": 4,
    "cancelled": 5,
}


def log(message):
    print(f"[bridge] {message}", flush=True)


def _text(value, size):
    """UTF-8 bytes, leaving room for the NUL that struct.Ns pads with."""
    return (value or "").encode("utf-8", "replace")[: size - 1]


def _num(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


def _duration(seconds):
    seconds = max(0, int(seconds))
    hours, rem = divmod(seconds, 3600)
    minutes = rem // 60
    if hours:
        return f"{hours}h {minutes:02d}m"
    return f"{minutes}m"


class MoonrakerClient:
    def __init__(self, bridge):
        self.bridge = bridge
        self.reader = None
        self.writer = None
        self.connected = False
        self.subscribed = False
        self.pending = {}
        self.next_id = 1
        self.state = {}
        self.dirty = True
        self.files = []
        self.macros = []
        self.history = []
        self.queue = []
        self.queue_state = ""
        self.current_filename = ""
        self.current_file = {}
        self._reader_task = None
        self._resub_lock = asyncio.Lock()

    async def run(self):
        while True:
            try:
                self.reader, self.writer = await asyncio.open_unix_connection(
                    MOONRAKER_SOCK, limit=1024 * 1024)
                self.connected = True
                log("connected to Moonraker")
                self._reader_task = asyncio.create_task(self._read_loop())
                await self._initial_sync()
                await self._reader_task
            except asyncio.CancelledError:
                raise
            except Exception as exc:
                log(f"Moonraker connection error: {exc}")
            finally:
                self.connected = False
                self.subscribed = False
                self._fail_pending("Moonraker disconnected")
                if self.writer is not None:
                    try:
                        self.writer.close()
                        await self.writer.wait_closed()
                    except Exception:
                        pass
                self.reader = None
                self.writer = None
                self.dirty = True
                self.bridge.write_snapshot()
            await asyncio.sleep(5)

    async def request(self, method, params=None, timeout=10.0):
        if not self.connected or self.writer is None:
            raise RuntimeError("Moonraker not connected")

        request_id = self.next_id
        self.next_id += 1
        future = asyncio.get_running_loop().create_future()
        self.pending[request_id] = future

        message = {"jsonrpc": "2.0", "method": method, "id": request_id}
        if params is not None:
            message["params"] = params

        try:
            self.writer.write(
                json.dumps(message, separators=(",", ":")).encode() + ETX)
            await self.writer.drain()
            return await asyncio.wait_for(future, timeout)
        finally:
            self.pending.pop(request_id, None)

    async def _read_loop(self):
        try:
            while True:
                raw = await self.reader.readuntil(ETX)
                if not raw:
                    return
                payload = raw[:-1]
                if not payload:
                    continue
                try:
                    message = json.loads(payload.decode("utf-8"))
                except Exception as exc:
                    log(f"bad JSON from Moonraker: {exc}")
                    continue

                if "id" in message and message["id"] in self.pending:
                    future = self.pending[message["id"]]
                    if future.done():
                        continue
                    if "error" in message:
                        error = message["error"]
                        future.set_exception(
                            RuntimeError(error.get("message", str(error))))
                    else:
                        future.set_result(message.get("result"))
                else:
                    await self._handle_notification(message)
        finally:
            self._fail_pending("Moonraker connection closed")

    async def _handle_notification(self, message):
        method = message.get("method", "")
        params = message.get("params") or []

        if method == "notify_status_update":
            if params and isinstance(params[0], dict):
                for obj, fields in params[0].items():
                    if isinstance(fields, dict):
                        self.state.setdefault(obj, {}).update(fields)
                    else:
                        self.state[obj] = fields
                self.dirty = True
                filename = (self.state.get("print_stats") or {}).get(
                    "filename", "")
                if filename != self.current_filename:
                    self.current_filename = filename
                    if filename:
                        asyncio.create_task(
                            self.refresh_current_file(filename))
                    else:
                        self.current_file = {}
                        self.dirty = True
        elif method == "notify_klippy_ready":
            log("Klippy ready")
            self.state.setdefault("webhooks", {})["state"] = "ready"
            self.dirty = True
            asyncio.create_task(self._resubscribe())
        elif method == "notify_klippy_shutdown":
            log("Klippy shutdown")
            webhooks = self.state.setdefault("webhooks", {})
            webhooks["state"] = "shutdown"
            webhooks["state_message"] = "Klipper is shut down"
            self.dirty = True
        elif method == "notify_klippy_disconnected":
            log("Klippy disconnected")
            webhooks = self.state.setdefault("webhooks", {})
            webhooks["state"] = "disconnected"
            webhooks["state_message"] = "Klipper is disconnected"
            self.dirty = True
        elif method == "notify_filelist_changed":
            self.dirty = True
            asyncio.create_task(self.refresh_files())
        elif method == "notify_history_changed":
            self.dirty = True
            asyncio.create_task(self.refresh_history())
        elif method == "notify_job_queue_changed":
            self.dirty = True
            asyncio.create_task(self.refresh_queue())
        elif method == "notify_gcode_response" and params:
            line = str(params[0])
            if line.startswith("!!") or "error" in line.lower():
                log(f"klipper: {line}")

    async def _initial_sync(self):
        while self.connected:
            try:
                info = await self.request("server.info")
                klippy_state = info.get("klippy_state", "unknown")
                self.state.setdefault("webhooks", {})["state"] = klippy_state
                self.dirty = True
                if klippy_state == "ready":
                    self.state.setdefault("webhooks", {})["state"] = "ready"
                    self.dirty = True
                    break
                log(f"waiting for Klippy ({klippy_state})")
            except Exception as exc:
                log(f"server.info failed: {exc}")
            await asyncio.sleep(2)

        while self.connected and not self.subscribed:
            await self._resubscribe()
            if not self.subscribed:
                await asyncio.sleep(2)

    async def _resubscribe(self):
        async with self._resub_lock:
            try:
                await self._subscribe()
            except Exception as exc:
                log(f"resubscribe failed: {exc}")

    async def _subscribe(self):
        objects = set()
        try:
            result = await self.request("printer.objects.list")
            if isinstance(result, dict):
                objects = set(result.get("objects", []))
        except Exception as exc:
            log(f"printer.objects.list failed: {exc}")

        wanted = {
            "webhooks": None,
            "print_stats": None,
            "virtual_sdcard": ["progress", "is_active", "file_path",
                               "file_position"],
            "display_status": ["progress", "message"],
            "extruder": ["temperature", "target"],
            "heater_bed": ["temperature", "target"],
            "fan": ["speed"],
            "gcode_move": ["speed_factor", "extrude_factor",
                           "homing_origin", "position"],
            "toolhead": ["position", "homed_axes"],
            "idle_timeout": ["state"],
            "probe": ["z_offset"],
            "bed_mesh": ["profile_name", "probed_matrix", "mesh_matrix"],
        }

        if objects:
            subscription = {name: fields for name, fields in wanted.items()
                            if name in objects}
            for name in objects:
                if name.startswith(("filament_switch_sensor",
                                    "filament_motion_sensor")):
                    subscription[name] = ["filament_detected", "enabled"]
            macros = []
            for name in objects:
                if not name.startswith("gcode_macro "):
                    continue
                macro = name[len("gcode_macro "):]
                if not macro.startswith("_"):
                    macros.append(macro)
            self.macros = sorted(macros)[:8]
            self.dirty = True
        else:
            subscription = wanted

        result = await self.request("printer.objects.subscribe",
                                    {"objects": subscription})
        status = result.get("status", {}) if isinstance(result, dict) else {}
        for obj, fields in status.items():
            if isinstance(fields, dict):
                self.state.setdefault(obj, {}).update(fields)
            else:
                self.state[obj] = fields

        self.subscribed = True
        self.dirty = True
        log(f"subscribed to {len(subscription)} objects")
        await self.refresh_files()
        await self.refresh_history()
        await self.refresh_queue()
        filename = (self.state.get("print_stats") or {}).get("filename", "")
        self.current_filename = filename
        if filename:
            await self.refresh_current_file(filename)

    async def refresh_current_file(self, filename):
        try:
            meta = await self.request("server.files.metadata",
                                      {"filename": filename})
        except Exception as exc:
            log(f"metadata failed: {exc}")
            return
        self.current_file = {
            "filename": filename,
            "gcode_start_byte": meta.get("gcode_start_byte"),
            "gcode_end_byte": meta.get("gcode_end_byte"),
            "estimated_time": meta.get("estimated_time"),
            "layer_offsets": self._read_layer_offsets(filename),
        }
        self.dirty = True

    @staticmethod
    def _read_layer_offsets(filename):
        path = os.path.join(GCODE_ROOT, filename)
        offsets = []
        try:
            position = 0
            with open(path, "rb") as handle:
                for line in handle:
                    if line.startswith(b";LAYER_CHANGE"):
                        offsets.append(position)
                    position += len(line)
        except OSError as exc:
            log(f"layer scan failed: {exc}")
        return offsets

    async def refresh_files(self):
        try:
            result = await self.request("server.files.list",
                                        {"root": "gcodes"})
        except Exception as exc:
            log(f"files.list failed: {exc}")
            return

        entries = []
        if isinstance(result, list):
            for item in result:
                if not isinstance(item, dict):
                    continue
                path = item.get("path", "")
                if path.lower().endswith((".gcode", ".gco", ".g")):
                    entries.append((_num(item.get("modified")), path))
        entries.sort(reverse=True)
        self.files = [path for _, path in entries[:8]]
        self.dirty = True

    async def refresh_history(self):
        try:
            result = await self.request("server.history.list", {"limit": 5})
        except Exception as exc:
            log(f"history.list failed: {exc}")
            return

        jobs = result.get("jobs", []) if isinstance(result, dict) else []
        jobs.sort(key=lambda job: _num(job.get("start_time")), reverse=True)
        self.history = [
            (os.path.basename(str(job.get("filename", "")).replace("\\", "/")),
             str(job.get("status", "")))
            for job in jobs[:5]
        ]
        self.dirty = True

    async def refresh_queue(self):
        try:
            result = await self.request("server.job_queue.status")
        except Exception as exc:
            log(f"job_queue.status failed: {exc}")
            return

        jobs = result.get("queued_jobs", []) if isinstance(result, dict) else []
        self.queue = [
            os.path.basename(str(job.get("filename", "")).replace("\\", "/"))
            for job in jobs[:5]
        ]
        self.queue_state = str(result.get("queue_state", "")) \
            if isinstance(result, dict) else ""
        self.dirty = True

    def _fail_pending(self, reason):
        for future in list(self.pending.values()):
            if not future.done():
                future.set_exception(RuntimeError(reason))
        self.pending.clear()


class Bridge:
    def __init__(self):
        self.client = MoonrakerClient(self)
        self.shm = None
        self.seq = 0
        self.control_server = None
        self.tasks = []

    def open_shm(self):
        fd = os.open(SHM_PATH, os.O_CREAT | os.O_RDWR, 0o600)
        try:
            os.ftruncate(fd, SHM_SIZE)
            self.shm = mmap.mmap(fd, SHM_SIZE)
        finally:
            os.close(fd)
        self.shm[:] = b"\x00" * SHM_SIZE

    def write_snapshot(self):
        if self.shm is None:
            return

        state = self.client.state
        webhooks = state.get("webhooks") or {}
        print_stats = state.get("print_stats") or {}
        virtual_sdcard = state.get("virtual_sdcard") or {}
        extruder = state.get("extruder") or {}
        heater_bed = state.get("heater_bed") or {}
        fan = state.get("fan") or {}
        gcode_move = state.get("gcode_move") or {}
        toolhead = state.get("toolhead") or {}

        # Match Mainsail's default "file-relative" progress: ignore the
        # slicer header/start G-code and measure the printed byte range.
        progress = _num(virtual_sdcard.get("progress"))
        file_position = virtual_sdcard.get("file_position")
        meta = self.client.current_file
        print_filename = print_stats.get("filename", "")
        if meta.get("filename") == print_filename and file_position is not None:
            start_byte = meta.get("gcode_start_byte")
            end_byte = meta.get("gcode_end_byte")
            if start_byte is not None and end_byte is not None \
                    and end_byte > start_byte:
                if file_position <= start_byte:
                    progress = 0.0
                elif file_position >= end_byte:
                    progress = 1.0
                else:
                    progress = (file_position - start_byte) / (
                        end_byte - start_byte)
        progress = min(1.0, max(0.0, progress))
        print_sec = int(_num(print_stats.get("print_duration")))
        total_sec = int(_num(print_stats.get("total_duration")))
        active_print = print_stats.get("state", "") in ("printing", "paused")
        eta_sec = 0
        if active_print and progress < 1.0:
            if meta.get("filename") == print_filename:
                estimated = _num(meta.get("estimated_time"))
                if estimated > 0:
                    eta_sec = max(0, int(estimated * (1.0 - progress)))
            if eta_sec == 0 and print_sec > 0 and progress > 0:
                eta_sec = max(0, int(print_sec / progress - print_sec))

        info = print_stats.get("info") or {}
        layer_current = info.get("current_layer")
        layer_total = info.get("total_layer")
        if layer_current is None or layer_total is None:
            offsets = meta.get("layer_offsets") or []
            if offsets and active_print:
                position = file_position if file_position is not None else 0
                layer_current = bisect.bisect_right(offsets, position)
                if layer_current < 1:
                    layer_current = 1
                layer_total = len(offsets)
                layer_text = f"{layer_current}/{layer_total}"
            else:
                layer_text = "-"
                layer_current = -1
                layer_total = -1
        else:
            layer_current = int(layer_current)
            layer_total = int(layer_total)
            layer_text = f"{layer_current}/{layer_total}"

        homing_origin = gcode_move.get("homing_origin") or [0, 0, 0, 0]
        position = toolhead.get("position") or [0, 0, 0, 0]
        z_offset_um = int(round(_num(
            homing_origin[2] if len(homing_origin) > 2 else 0) * 1000))
        pos_um = [int(round(_num(position[i]) * 1000))
                  if i < len(position) else 0 for i in range(3)]

        homed = toolhead.get("homed_axes") or ""
        homed_axes = (1 if "x" in homed else 0) | \
                     (2 if "y" in homed else 0) | \
                     (4 if "z" in homed else 0)

        filename = print_stats.get("filename") or ""
        filename = os.path.basename(filename.replace("\\", "/"))

        klippy_state = KLIPPY_STATES.get(webhooks.get("state", ""), 0)
        print_state = PRINT_STATES.get(print_stats.get("state", ""), 0)
        eta_text = _duration(eta_sec) if eta_sec > 0 else "-"

        file_count = min(len(self.client.files), 8)
        file_paths = (self.client.files + [""] * 8)[:8]
        macro_count = min(len(self.client.macros), 8)
        macro_names = (self.client.macros + [""] * 8)[:8]
        history_count = min(len(self.client.history), 5)
        history = (self.client.history + [("", "")] * 5)[:5]
        queue_count = min(len(self.client.queue), 5)
        queue = (self.client.queue + [""] * 5)[:5]

        bed_mesh = state.get("bed_mesh") or {}
        matrix = bed_mesh.get("probed_matrix") or bed_mesh.get("mesh_matrix") or []
        mesh_rows = min(len(matrix), 9) if isinstance(matrix, list) else 0
        mesh_cols = 0
        if mesh_rows and isinstance(matrix[0], list):
            mesh_cols = min(len(matrix[0]), 9)
        mesh_z = [0] * 81
        for r in range(mesh_rows):
            row = matrix[r]
            if not isinstance(row, list):
                continue
            for c in range(min(len(row), mesh_cols)):
                mesh_z[r * 9 + c] = int(round(_num(row[c]) * 1000))

        filament_present = -1
        for key, value in state.items():
            if key.startswith(("filament_switch_sensor",
                               "filament_motion_sensor")):
                if isinstance(value, dict):
                    filament_present = 1 if value.get("filament_detected") else 0
                break
        queue_state = {"ready": 1, "paused": 2, "printing": 3}.get(
            self.client.queue_state, 0)

        self.seq = (self.seq + 2) & 0x7FFFFFFF
        seq = self.seq
        struct.pack_into("<i", self.shm, 8, seq - 1)  # odd: writing
        struct.pack_into(
            SHM_FORMAT, self.shm, 0,
            MAGIC, VERSION, seq,
            1 if self.client.connected else 0,
            klippy_state, print_state,
            int(progress * 1000),
            print_sec, total_sec, eta_sec,
            int(_num(print_stats.get("filament_used"))),
            int(round(_num(extruder.get("temperature")) * 10)),
            int(round(_num(extruder.get("target")) * 10)),
            int(round(_num(heater_bed.get("temperature")) * 10)),
            int(round(_num(heater_bed.get("target")) * 10)),
            int(round(_num(fan.get("speed")) * 100)),
            int(round(_num(gcode_move.get("speed_factor")) * 100)),
            int(round(_num(gcode_move.get("extrude_factor")) * 100)),
            z_offset_um,
            pos_um[0], pos_um[1], pos_um[2], homed_axes,
            layer_current, layer_total,
            int(time.monotonic() * 1000) & 0x7FFFFFFF,
            _text(filename, 128),
            _text(webhooks.get("state_message", ""), 128),
            _text(eta_text, 16),
            _text(layer_text, 16),
            file_count,
            *[_text(file_paths[i], 96) for i in range(8)],
            macro_count,
            *[_text(macro_names[i], 48) for i in range(8)],
            history_count,
            *[_text(history[i][0], 96) for i in range(5)],
            *[_text(history[i][1], 16) for i in range(5)],
            queue_count,
            *[_text(queue[i], 96) for i in range(5)],
            mesh_rows,
            mesh_cols,
            *mesh_z,
            filament_present,
            queue_state,
        )

    async def _writer_loop(self):
        while True:
            await asyncio.sleep(0.2)
            if self.client.dirty:
                self.client.dirty = False
                try:
                    self.write_snapshot()
                except Exception as exc:
                    log(f"snapshot write failed: {exc}")

    async def _file_loop(self):
        while True:
            await asyncio.sleep(30)
            if self.client.connected:
                await self.client.refresh_files()
                await self.client.refresh_history()
                await self.client.refresh_queue()

    async def _handle_control(self, reader, writer):
        try:
            line = await asyncio.wait_for(reader.readline(), 3)
            if not line:
                return
            request = json.loads(line.decode("utf-8"))
            result = await self._dispatch(request.get("op"), request)
            writer.write(
                (json.dumps({"ok": True, "result": result}) + "\n").encode())
            await writer.drain()
        except Exception as exc:
            try:
                writer.write(
                    (json.dumps({"ok": False, "error": str(exc)}) + "\n")
                    .encode())
                await writer.drain()
            except Exception:
                pass
        finally:
            writer.close()
            try:
                await writer.wait_closed()
            except Exception:
                pass

    async def _dispatch(self, op, request):
        client = self.client
        if not client.connected:
            raise RuntimeError("Moonraker not connected")

        if op == "pause":
            return await client.request("printer.print.pause")
        if op == "resume":
            return await client.request("printer.print.resume")
        if op == "cancel":
            return await client.request("printer.print.cancel")
        if op == "estop":
            return await client.request("printer.emergency_stop")
        if op == "firmware_restart":
            return await client.request("printer.firmware_restart")
        if op == "reboot":
            return await client.request("machine.reboot")
        if op == "shutdown":
            return await client.request("machine.shutdown")
        if op == "job_queue_start":
            return await client.request("server.job_queue.start")
        if op == "job_queue_pause":
            return await client.request("server.job_queue.pause")
        if op == "start_print":
            return await client.request("printer.print.start",
                                        {"filename": request["filename"]})
        if op == "gcode":
            return await client.request("printer.gcode.script",
                                        {"script": request["script"]})
        if op == "set_heat":
            script = ("SET_HEATER_TEMPERATURE "
                      f"HEATER={request['heater']} "
                      f"TARGET={float(request['target']):.1f}")
            return await client.request("printer.gcode.script",
                                        {"script": script})
        if op == "home":
            axes = request.get("axes", "")
            script = "G28" + (f" {axes}" if axes else "")
            return await client.request("printer.gcode.script",
                                        {"script": script})
        if op == "jog":
            axis = str(request["axis"]).upper()
            distance = float(request["distance"])
            speed = float(request.get("speed", 600))
            script = (f"G91\nG1 {axis}{distance:.3f} F{speed:.0f}\nG90")
            return await client.request("printer.gcode.script",
                                        {"script": script})
        if op == "mesh_calibrate":
            script = "BED_MESH_CALIBRATE"
            if request.get("profile"):
                script += f" PROFILE={request['profile']}"
            return await client.request("printer.gcode.script",
                                        {"script": script})
        if op == "mesh_profile":
            action = str(request["action"]).upper()
            script = f"BED_MESH_PROFILE {action}={request['name']}"
            if action in ("SAVE", "REMOVE"):
                script += "\nSAVE_CONFIG"
            return await client.request("printer.gcode.script",
                                        {"script": script})
        raise ValueError(f"unknown op: {op!r}")

    async def start(self):
        self.open_shm()
        self.write_snapshot()

        try:
            os.unlink(CONTROL_SOCK)
        except FileNotFoundError:
            pass
        self.control_server = await asyncio.start_unix_server(
            self._handle_control, path=CONTROL_SOCK, limit=1024 * 1024)
        os.chmod(CONTROL_SOCK, 0o666)

        self.tasks.append(asyncio.create_task(self.client.run()))
        self.tasks.append(asyncio.create_task(self._writer_loop()))
        self.tasks.append(asyncio.create_task(self._file_loop()))
        log(f"state: {SHM_PATH} ({SHM_SIZE} bytes)")
        log(f"control: {CONTROL_SOCK}")

    async def stop(self):
        for task in self.tasks:
            task.cancel()
        await asyncio.gather(*self.tasks, return_exceptions=True)

        if self.control_server is not None:
            self.control_server.close()
            await self.control_server.wait_closed()
        try:
            os.unlink(CONTROL_SOCK)
        except FileNotFoundError:
            pass

        if self.shm is not None:
            self.shm.close()
            self.shm = None
        try:
            os.unlink(SHM_PATH)
        except FileNotFoundError:
            pass


async def main():
    bridge = Bridge()
    await bridge.start()

    stop = asyncio.Event()
    loop = asyncio.get_running_loop()
    for sig in (signal.SIGINT, signal.SIGTERM):
        loop.add_signal_handler(sig, stop.set)
    await stop.wait()
    await bridge.stop()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass

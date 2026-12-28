"""Run the built ROM without a screen, through the mGBA libretro core.

Needs the core (Debian/Ubuntu: apt install libretro-mgba) and, to look up
where things are in memory, arm-none-eabi-nm (already needed to build).
"""
import ctypes
import os
import struct
import subprocess
import zlib

CORE_PATHS = [
    os.environ.get('MGBA_LIBRETRO', ''),
    '/usr/lib/x86_64-linux-gnu/libretro/mgba_libretro.so',
    '/usr/lib/aarch64-linux-gnu/libretro/mgba_libretro.so',
    '/usr/lib/libretro/mgba_libretro.so',
]

B, Y, SELECT, START, UP, DOWN, LEFT, RIGHT, A, X, L, R = range(12)

ENV_SET_PIXEL_FORMAT = 10
ENV_GET_SYSTEM_DIRECTORY = 9
ENV_GET_SAVE_DIRECTORY = 31
ENV_SET_MEMORY_MAPS = 36 | 0x10000
MEMORY_SAVE_RAM = 0


class GameInfo(ctypes.Structure):
    _fields_ = [('path', ctypes.c_char_p), ('data', ctypes.c_void_p),
                ('size', ctypes.c_size_t), ('meta', ctypes.c_char_p)]


class MemoryDescriptor(ctypes.Structure):
    _fields_ = [('flags', ctypes.c_uint64), ('ptr', ctypes.c_void_p),
                ('offset', ctypes.c_size_t), ('start', ctypes.c_size_t),
                ('select', ctypes.c_size_t), ('disconnect', ctypes.c_size_t),
                ('len', ctypes.c_size_t), ('addrspace', ctypes.c_char_p)]


class MemoryMap(ctypes.Structure):
    _fields_ = [('descriptors', ctypes.POINTER(MemoryDescriptor)), ('num', ctypes.c_uint)]


ENV_CB = ctypes.CFUNCTYPE(ctypes.c_bool, ctypes.c_uint, ctypes.c_void_p)
VIDEO_CB = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_size_t)
AUDIO_CB = ctypes.CFUNCTYPE(None, ctypes.c_int16, ctypes.c_int16)
AUDIO_BATCH_CB = ctypes.CFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t)
POLL_CB = ctypes.CFUNCTYPE(None)
STATE_CB = ctypes.CFUNCTYPE(ctypes.c_int16, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint)


def symbols(elf_path, names):
    """Addresses of the named symbols in the ELF next to the ROM."""
    out = subprocess.run(['arm-none-eabi-nm', elf_path], capture_output=True, text=True, check=True).stdout
    found = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] in names:
            found[parts[2]] = int(parts[0], 16)
    missing = [n for n in names if n not in found]
    if missing:
        raise RuntimeError(f'symbols not in {elf_path}: {", ".join(missing)}')
    return found


class Emulator:
    def __init__(self, rom_path, save_bytes=None):
        core_path = next((p for p in CORE_PATHS if p and os.path.exists(p)), None)
        if core_path is None:
            raise RuntimeError('mGBA libretro core not found (apt install libretro-mgba, or set MGBA_LIBRETRO)')
        self.core = ctypes.CDLL(core_path)
        self.regions = []
        self.pressed = set()
        self.frame = None
        self.pixel_format = 0
        self._dirs = ctypes.create_string_buffer(b'/tmp')

        self._env = ENV_CB(self._environment)
        self._video = VIDEO_CB(self._video_refresh)
        self._audio = AUDIO_CB(lambda l, r: None)
        self._audio_batch = AUDIO_BATCH_CB(lambda data, frames: frames)
        self._poll = POLL_CB(lambda: None)
        self._state = STATE_CB(lambda port, device, index, button:
                               1 if port == 0 and button in self.pressed else 0)
        core = self.core
        core.retro_set_environment(self._env)
        core.retro_set_video_refresh(self._video)
        core.retro_set_audio_sample(self._audio)
        core.retro_set_audio_sample_batch(self._audio_batch)
        core.retro_set_input_poll(self._poll)
        core.retro_set_input_state(self._state)
        core.retro_init()

        with open(rom_path, 'rb') as f:
            self._rom = f.read()
        self._rom_buf = ctypes.create_string_buffer(self._rom, len(self._rom))
        info = GameInfo(rom_path.encode(), ctypes.cast(self._rom_buf, ctypes.c_void_p), len(self._rom), None)
        core.retro_load_game.restype = ctypes.c_bool
        if not core.retro_load_game(ctypes.byref(info)):
            raise RuntimeError(f'core refused {rom_path}')
        core.retro_get_memory_data.restype = ctypes.c_void_p
        core.retro_get_memory_size.restype = ctypes.c_size_t
        if save_bytes is not None:
            self.write_save(save_bytes)
            core.retro_reset()

    # --- libretro callbacks --------------------------------------------------
    def _environment(self, cmd, data):
        if cmd == ENV_SET_PIXEL_FORMAT:
            self.pixel_format = ctypes.cast(data, ctypes.POINTER(ctypes.c_int))[0]
            return True
        if cmd in (ENV_GET_SYSTEM_DIRECTORY, ENV_GET_SAVE_DIRECTORY):
            ctypes.cast(data, ctypes.POINTER(ctypes.c_char_p))[0] = ctypes.cast(self._dirs, ctypes.c_char_p)
            return True
        if cmd == ENV_SET_MEMORY_MAPS:
            memory_map = ctypes.cast(data, ctypes.POINTER(MemoryMap))[0]
            self.regions = [(d.start, d.len, d.ptr) for d in
                            (memory_map.descriptors[i] for i in range(memory_map.num)) if d.ptr]
            return True
        return False

    def _video_refresh(self, data, width, height, pitch):
        if data:
            self.frame = (ctypes.string_at(data, pitch * height), width, height, pitch)

    # --- driving the game ----------------------------------------------------
    def run(self, frames, *buttons):
        self.pressed = set(buttons)
        for _ in range(frames):
            self.core.retro_run()
        self.pressed = set()

    def press(self, button, hold=4, wait=12):
        self.run(hold, button)
        self.run(wait)

    # --- memory --------------------------------------------------------------
    def read(self, address, size):
        for start, length, ptr in self.regions:
            if start <= address and address + size <= start + length:
                return ctypes.string_at(ptr + (address - start), size)
        raise RuntimeError(f'address {address:08X} is not mapped')

    def write(self, address, data):
        for start, length, ptr in self.regions:
            if start <= address and address + len(data) <= start + length:
                ctypes.memmove(ptr + (address - start), bytes(data), len(data))
                return
        raise RuntimeError(f'address {address:08X} is not mapped')

    def u32(self, address):
        return struct.unpack('<I', self.read(address, 4))[0]

    def u8(self, address):
        return self.read(address, 1)[0]

    def read_save(self):
        size = self.core.retro_get_memory_size(MEMORY_SAVE_RAM)
        return ctypes.string_at(self.core.retro_get_memory_data(MEMORY_SAVE_RAM), size)

    def write_save(self, data):
        size = self.core.retro_get_memory_size(MEMORY_SAVE_RAM)
        if len(data) > size:
            raise RuntimeError(f'save is {len(data)} bytes, the cartridge holds {size}')
        ctypes.memmove(self.core.retro_get_memory_data(MEMORY_SAVE_RAM), data, len(data))

    # --- pictures ------------------------------------------------------------
    def screenshot(self, path):
        raw, width, height, pitch = self.frame
        rows = []
        for y in range(height):
            line = raw[y * pitch:y * pitch + pitch]
            row = bytearray([0])
            if self.pixel_format == 1:      # XRGB8888
                for x in range(width):
                    b, g, r = line[x * 4], line[x * 4 + 1], line[x * 4 + 2]
                    row += bytes((r, g, b))
            else:                           # RGB565 (2) or 0RGB1555 (0)
                for x in range(width):
                    v = line[x * 2] | (line[x * 2 + 1] << 8)
                    if self.pixel_format == 2:
                        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
                        row += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
                    else:
                        r, g, b = (v >> 10) & 31, (v >> 5) & 31, v & 31
                        row += bytes((r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2))
            rows.append(bytes(row))

        def chunk(kind, body):
            return (struct.pack('>I', len(body)) + kind + body
                    + struct.pack('>I', zlib.crc32(kind + body) & 0xFFFFFFFF))
        png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
               + chunk(b'IDAT', zlib.compress(b''.join(rows))) + chunk(b'IEND', b''))
        with open(path, 'wb') as f:
            f.write(png)

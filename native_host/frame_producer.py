"""Step 1 test producer: publish an RGBA frame to the native host."""
import mmap, os, struct, time
from pathlib import Path

W, H = 1280, 720
HEADER = struct.calcsize("<6I512B2iI4xQ")
# Python struct layout must match FrameHeader: 6 u32, 512 u8, 2 i32, u32, u64
SIZE = HEADER + W * H * 4
path = "/dev/shm/settlewest_frame"
with open(path, "wb") as f:
    f.truncate(SIZE)
fd = os.open(path, os.O_RDWR)
hdr = mmap.mmap(fd, SIZE, access=mmap.ACCESS_WRITE)
struct.pack_into("<6I512B2iI4xQ", hdr, 0, 0x53574652, 1, W, H, 0, 0,
                 *([0] * 512), W // 2, H // 2, 0, 0)
pix = bytearray(W * H * 4)
for y in range(H):
    for x in range(W):
        i = (y * W + x) * 4
        pix[i:i+4] = bytes(((x * 255) // W, (y * 255) // H, 80, 255))
off = HEADER
try:
    for _ in range(600):
        if struct.unpack_from("I", hdr, 20)[0]:
            break
        hdr[off:off + len(pix)] = pix
        seq = struct.unpack_from("I", hdr, 16)[0] + 1
        struct.pack_into("I", hdr, 16, seq)
        time.sleep(1 / 60)
finally:
    hdr.close(); os.close(fd)

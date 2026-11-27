"""Optional fixed, physically allocated journal slot for V54 inversion.
The small publication marker remains atomic; state and directory publication
still need filesystem headroom. Single cooperative owner; not power-loss proof.
"""
import fcntl
import os
import pathlib
import stat
import struct

from session54 import atomic, cut, digest, syncdir, read_bounded
from relocate import write_at

CAPACITY = 16 << 20
NAME = 'inversion-reserve'
MAGIC = b'INV54RS1'
MARK = struct.Struct('<8sQQQ32s')  # magic, device, inode, payload length, SHA256


def open_slot(root):
    fd = os.open(root / NAME, os.O_RDWR | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        st = os.fstat(fd)
        if (not stat.S_ISREG(st.st_mode) or st.st_nlink != 1 or
                st.st_dev != root.stat().st_dev or st.st_size != CAPACITY or
                st.st_blocks * 512 < CAPACITY):
            raise ValueError('journal reservation not physically allocated')
        return fd
    except BaseException:
        os.close(fd)
        raise


def slot_id(root):
    fd = open_slot(root)
    try:
        st = os.fstat(fd)
        return [st.st_dev, st.st_ino, st.st_size]
    finally:
        os.close(fd)


def provision(root):
    """Explicit admission step, before any pending inversion. No sparse fallback."""
    root = pathlib.Path(root).resolve(strict=True)
    lock = os.open(root / 'lock', os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if any((root / n).exists() for n in ('inversion', 'inversion-redo', 'global-inversion', 'redo')):
            raise ValueError('operation pending')
        fs = os.statvfs(root)
        if fs.f_bavail * fs.f_frsize < (1 << 30) + CAPACITY + 3 * CAPACITY:
            raise RuntimeError('reservation admission headroom')
        cg = pathlib.Path('/sys/fs/cgroup')
        lim = (cg / 'memory.max').read_text().strip()
        if lim != 'max' and int(lim) - int((cg / 'memory.current').read_text()) < (512 << 20) + 9 * CAPACITY:
            raise RuntimeError('reservation memory headroom')
        path = root / NAME
        fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
        try:
            os.posix_fallocate(fd, 0, CAPACITY)
            os.fsync(fd)
            if os.fstat(fd).st_blocks * 512 < CAPACITY:
                raise ValueError('reservation is sparse')
            syncdir(root)
        except BaseException:
            path.unlink()
            syncdir(root)
            raise
        finally:
            os.close(fd)
    finally:
        os.close(lock)


def publish(root, marker, data, wanted=''):
    if marker.exists() or not 0 < len(data) <= CAPACITY:
        raise ValueError('reserved journal bounds or pending publication')
    fd = open_slot(root)
    try:
        st = os.fstat(fd)
        half = len(data) // 2
        write_at(fd, data[:half], 0)
        cut('reserve-half', wanted)
        write_at(fd, data[half:], half)
        cut('reserve-write', wanted)
        os.fdatasync(fd)
        cut('reserve-sync', wanted)
        atomic(marker, MARK.pack(MAGIC, st.st_dev, st.st_ino, len(data), digest(data)), wanted, 'redo')
    finally:
        os.close(fd)


def load(root, raw):
    if not raw.startswith(MAGIC):
        return raw
    if len(raw) != MARK.size:
        raise ValueError('reservation marker size')
    magic, dev, ino, n, checksum = MARK.unpack(raw)
    if not 0 < n <= CAPACITY:
        raise ValueError('reserved payload length')
    fd = open_slot(root)
    try:
        st = os.fstat(fd)
        if (st.st_dev, st.st_ino) != (dev, ino):
            raise ValueError('reservation identity')
        data = os.pread(fd, n, 0)
        if len(data) != n or digest(data) != checksum:
            raise ValueError('reserved payload checksum')
        return data
    finally:
        os.close(fd)


def release(root):
    """Return allocated slot space only while no local operation is pending."""
    root = pathlib.Path(root).resolve(strict=True)
    lock = os.open(root / 'lock', os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if any((root / n).exists() for n in ('inversion', 'inversion-redo', 'global-inversion', 'redo')):
            raise ValueError('operation pending')
        (root / NAME).unlink()
        syncdir(root)
    finally:
        os.close(lock)


if __name__ == '__main__':
    import sys
    if len(sys.argv) != 3 or sys.argv[1] not in ("provision", "release"):
        raise SystemExit("usage: reserve54.py provision|release ROOT")
    {"provision": provision, "release": release}[sys.argv[1]](sys.argv[2])

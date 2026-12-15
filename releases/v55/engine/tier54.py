"""Linux tier identification and headroom checks. Unknown filesystems use disk floor.
The cgroup floor is independent and is never reduced by the tmpfs classification.
"""
import ctypes, os, pathlib
M=1<<20
DISK_FLOOR=1024*M
TMPFS_FLOOR=512*M
MEMORY_FLOOR=512*M
TMPFS_MAGIC=0x01021994
CG=pathlib.Path('/sys/fs/cgroup')
# Linux statfs begins with signed long f_type; oversized aligned storage avoids
# libc structure layout assumptions beyond that field. Fail closed on error.
_libc=ctypes.CDLL(None,use_errno=True)
_statfs=getattr(_libc,'fstatfs',None)
if _statfs is not None:
    _statfs.argtypes=[ctypes.c_int,ctypes.c_void_p];_statfs.restype=ctypes.c_int

def tmpfs_fd(fd):
    b=(ctypes.c_long*32)()
    return _statfs is not None and _statfs(fd,ctypes.byref(b))==0 and b[0]==TMPFS_MAGIC

def fs_budget(root):
    fd=os.open(root,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        s=os.fstatvfs(fd)
        return (TMPFS_FLOOR if tmpfs_fd(fd) else DISK_FLOOR,s.f_bavail*s.f_frsize)
    finally:os.close(fd)

def guard_fs(root,workspace,message):
    floor,free=fs_budget(root)
    if free<floor+workspace:raise RuntimeError(message)

def evict_disk(fd,off,n):
    """Advisory only; never free tmpfs or change logical bytes. Call after sync."""
    if tmpfs_fd(fd):return
    a=(off+4095)&~4095;b=(off+n)&~4095
    if b>a:os.posix_fadvise(fd,a,b-a,os.POSIX_FADV_DONTNEED)


def evict_completed(fd,off,n):
    """Evict complete 16 MiB windows after synchronized sequential base writes.
    The window may include prior durable bytes, never changes their content.
    On the last chunk, also release the index and tail.
    """
    if tmpfs_fd(fd):return
    unit=16*M;end=off+n;size=os.fstat(fd).st_size
    if end==size:
        os.posix_fadvise(fd,0,0,os.POSIX_FADV_DONTNEED);return
    a=off//unit*unit;b=end//unit*unit
    if b>a:os.posix_fadvise(fd,a,b-a,os.POSIX_FADV_DONTNEED)

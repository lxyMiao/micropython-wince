import vfs,wincevfs

print("start")
ce_vfs = wincevfs.VfsWinCE()
print("wince vfs")

vfs.mount(ce_vfs, "/wince")
print("WinCE VFS mounted!")

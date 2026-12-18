import subprocess as sp,os,pathlib as p,sys,concurrent.futures as cf
s="OpenOrbis/PS4Toolchain"
z="compiler/ziglang/zig.exe"
def run(*a): sp.run(a,check=True)
names='acls attrib attrlist bitmap bootsect cache collate compat compress debug device dir ea efs index inode ioctl lcnalloc logfile logging mft misc mst object_id realpath reparse runlist security unistr unix_io volume xattrs'.split()
def compile(a):
 f='nt/libntfs-3g/'+a+'.c' if a in names else a+'.c'
 if not os.path.exists(a+'.o') or os.stat(f).st_mtime>os.stat(a+'.o').st_mtime:
  run(z,'clang','--target=x86_64-pc-freebsd12-elf','-nostdinc','-isystem',s+'/include','-idirafter','compiler/ziglang/lib/include','-fPIC','-funwind-tables','-O2','-ffunction-sections','-fdata-sections','-D__PS4__=1','-DORBIS=1','-D__ORBIS__=1','-IGoldHEN_Plugins_SDK-HEAD/include','-Int/include','-Int','-DHAVE_CONFIG_H','-include','nt/ps4_config.h','-Int/include/ntfs-3g','-D__BSD_VISIBLE=1','-D_BSD_SOURCE=1','-DNTFS_DISABLE_DEBUG_LOGGING','-w','-c',f,'-o',a+'.o')
with cf.ThreadPoolExecutor(5) as pool:list(pool.map(compile,names))
if 'lib' in sys.argv:quit()
for a in ['GoldHEN','Syscall','main']:compile(a)
run(z,'ld.lld','-m','elf_x86_64','-pie','--script',s+'/link.x','--eh-frame-hdr','--gc-sections','-L'+s+'/lib',s+'/lib/crt1.o','main.o','GoldHEN.o','Syscall.o',*[a+'.o' for a in names],*('-l'+a for a in 'SDL2 c kernel SceUserService SceVideoOut SceAudioOut ScePad SceSysmodule'.split()),'-o','port.elf')



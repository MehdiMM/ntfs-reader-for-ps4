import os,subprocess as sp,shutil,pathlib as p
s=p.Path("OpenOrbis/PS4Toolchain").resolve()
os.environ.update(OO_PS4_TOOLCHAIN=str(s),DOTNET_ROLL_FORWARD="Major")
def run(tool,*args):sp.run([s/'bin/windows'/(tool+'.exe'),*args],check=True)
run('create-fself','-in=port.elf','-out=port.oelf','-eboot=eboot.bin','-paid=0x3800000000000011')
assert os.path.getsize('eboot.bin')>100000
for d in ['sce_module','sce_sys']:shutil.copytree(s/'samples/SDL2'/d,d,dirs_exist_ok=True)
if os.path.exists("icon.png"):shutil.copyfile("icon.png","sce_sys/icon0.png")
tool='PkgTool.Core'
f='sce_sys/param.sfo'
id='IV0000-PORT04201_00-NTFSBROWSER00001'
run(tool,'sfo_new',f)
for k,v,l in [('APP_TYPE',1,4),('APP_VER','01.02',8),('ATTRIBUTE',0,4),('CATEGORY','gd',4),('CONTENT_ID',id,48),('DOWNLOAD_DATA_SIZE',0,4),('SYSTEM_VER',0,4),('TITLE','Port - NTFS Browser',128),('TITLE_ID','PORT04201',12),('VERSION','01.02',8)]:
 run(tool,'sfo_setentry',f,k,'--type','Integer' if type(v)==int else 'Utf8','--maxsize',str(l),'--value',str(v))
run('create-gp4','-out=port.gp4','-content-id='+id,'-files=eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx font.ttf')
run(tool,'pkg_build','port.gp4','.')
shutil.copyfile(id+'.pkg','../outputs/v1.02/Port-NTFS-1.02.pkg')

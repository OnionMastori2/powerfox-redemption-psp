'''Finds the three original SWFs (by checksum, any file name) and exports what conv.py needs from them.
usage: prepare.py FILE_OR_FOLDER...'''
import sys,os,glob,hashlib,shutil,subprocess
from paths import WORK,FFDEC
GAMES={'ebf017c30063a9579cd5ed8dcbb98e30':('pf2','Powerfox 2'),'5f80b882da4415b02e7909ad4184c8ce':('pf3','Powerfox 3'),'7a7fdcee182eee907b35abede980008c':('pf4','Powerfox 4')}
FRAMES={'pf2':'4,31','pf3':'7,52,98'}  # stages whose bosses get a portrait
def ffdec(*a):
    r=subprocess.run(['java','-Djava.awt.headless=true','-jar',f'{FFDEC}/ffdec.jar',*a],capture_output=True,text=True)
    if r.returncode: sys.exit('ffdec failed: '+' '.join(a)+'\n'+r.stdout[-800:]+r.stderr[-800:])
files=[]
for a in sys.argv[1:]: files+=glob.glob(glob.escape(a)+'/*.swf') if os.path.isdir(a) else [a]
os.makedirs(f'{WORK}/swf',exist_ok=True); found={}
for f in files:
    g=GAMES.get(hashlib.md5(open(f,'rb').read()).hexdigest())
    if g: found[g[0]]=f
    else: print('not one of the supported versions:',f)
miss=[n for k,n in GAMES.values() if k not in found]
if miss: sys.exit('Missing: '+', '.join(miss)+'. See README.md for the exact files.')
for g,f in sorted(found.items()):
    shutil.copyfile(f,f'{WORK}/swf/{g}.swf'); swf=f'{WORK}/swf/{g}.swf'; print(g,'<-',f)
    if not os.path.isdir(f'{WORK}/out/{g}/sounds'): ffdec('-export','sound',f'{WORK}/out/{g}/sounds',swf)
    if g in FRAMES and not os.path.isdir(f'{WORK}/big/{g}'): ffdec('-format','frame:png','-zoom','3','-select',FRAMES[g],'-export','frame',f'{WORK}/big/{g}',swf)
if not os.path.isdir(f'{WORK}/big/logo'): ffdec('-format','sprite:png','-zoom','2','-selectid','263','-export','sprite',f'{WORK}/big/logo',f'{WORK}/swf/pf4.swf')

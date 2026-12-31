'''XMB icon and background, cropped from the title screen that the desktop build renders.'''
import subprocess
from PIL import Image
from paths import WORK,SRC
subprocess.run([f'{WORK}/host',f'{WORK}/data',f'{WORK}/title','g3','t170','s'],check=True,capture_output=True,env={'HH':'272'})
im=Image.open(f'{WORK}/title.ppm').crop((48,0,432,212))
im.crop((5,0,379,212)).resize((480,272),Image.LANCZOS).save(f'{SRC}/PIC1.PNG'); im.resize((144,80),Image.LANCZOS).save(f'{SRC}/ICON0.PNG')

import os
REPO=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC=f'{REPO}/src'
WORK=os.environ.get('PF_WORK',f'{REPO}/build')
FFDEC=os.environ.get('FFDEC',f'{WORK}/ffdec')

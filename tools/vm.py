"""Manage only the two REaOS lab guests. No user-supplied paths or devices."""
from pathlib import Path
import subprocess as sp, os, sys, hashlib, json, uuid
root=Path(__file__).resolve().parents[1]/'out'
os.environ['VBOX_USER_HOME']=str(root/'registry')
os.chdir(root)
mode,action=sys.argv[1:3]
if mode not in ('bios','efi'): raise SystemExit('bios or efi')
profile=os.environ.get("REAOS_PROFILE","Lab")
if profile not in ("Lab","Desktop","Check"): raise SystemExit("Unknown REaOS profile")
name='REaOS-'+profile+'-'+mode
folder=root/name
iso=root/'REaOS-v0.0.1-x86_64.iso'
def vb(*args):
    return sp.check_output(['VBoxManage',*map(str,args)],text=True).strip()
def require(ok,msg):
    if not ok: raise SystemExit(msg)
def regular(path):
    require(path.is_file() and not path.is_symlink() and path.resolve()==path and path.stat().st_nlink==1,str(path))
def info(cmd,*args):
    pairs=(x.split('=',1) for x in vb(cmd,*args,'--machinereadable').splitlines() if '=' in x)
    return {k.strip('"'):v.strip('"') for k,v in pairs}
def check_iso():
    regular(iso)
    require(hashlib.sha256(iso.read_bytes()).hexdigest()==(root/'SHA256SUMS').read_text().split()[0],'ISO checksum')
def attach(port,dev,typ,path):
    vb('storageattach',name,'--storagectl','IDE','--port',port,'--device',dev,'--type',typ,'--medium',path)
if action=='create':
    check_iso()
    require(not folder.exists() and not folder.is_symlink(),'existing VM folder')
    regular(root/'data.img')
    require(hashlib.sha256((root/'data.img').read_bytes()).hexdigest()==(root/'SHA256SUMS').read_text().split()[2],'data checksum')
    machine=str(uuid.uuid4())
    vb('createvm','--name',name,'--uuid',machine,'--ostype','Other_64','--basefolder',root,'--register')
    vb('modifyvm',machine,'--firmware',mode,'--memory',1024,'--cpus',1,'--ioapic','on','--graphicscontroller','vboxsvga','--vram',32,'--mouse','ps2','--keyboard','ps2','--nic1','none','--boot1','dvd','--boot2','disk','--boot3','none','--boot4','none','--uart1','0x3f8',4,'--uartmode1','file',folder/'serial.log')
    vb('storagectl',machine,'--name','IDE','--add','ide','--controller','PIIX4')
    blank=folder/'empty.img'
    with blank.open('xb') as f:
        f.write(b'REAOS-EMPTY-V1!!'+uuid.UUID(machine).bytes)
        f.truncate(32*1024*1024)
    require(info('showvminfo',name)['UUID']==machine,'profile mismatch')
    ids=[machine]
    for d,raw in enumerate([blank,root/'data.img']):
        path=folder/f'disk{d}.vdi'
        require(not path.exists() and not path.is_symlink(),'refusing existing disk')
        vb('convertfromraw',raw,path)
        regular(path)
        ids.append(vb('showmediuminfo','disk',path).splitlines()[0].split()[-1])
        attach(0,d,'hdd',path)
    attach(1,0,'dvddrive',iso)
    (folder/'ids.json').write_text(json.dumps(ids))
    print(ids)
    sys.exit()
regular(folder/'ids.json')
machine,*ids=json.loads((folder/'ids.json').read_text())
m=info('showvminfo',machine)
require(m['name']==name and Path(m['CfgFile'])==folder/(name+'.vbox'),'unexpected vm')
for i in range(2):
    p=folder/f'disk{i}.vdi'
    regular(p)
    require(m.get(f'IDE-0-{i}')==str(p) and m.get(f'IDE-ImageUUID-0-{i}')==ids[i],'disk mismatch')
require(not any(k.startswith('SharedFolder') or (k.startswith('nic') and k[3:].isdigit() and v!='none') or ('-ImageUUID-' in k and k not in ['IDE-ImageUUID-0-0','IDE-ImageUUID-0-1','IDE-ImageUUID-1-0']) for k,v in m.items()),'unexpected device')
require(m.get('usb','off')=='off' and m.get('ehci','off')=='off' and m.get('xhci','off')=='off','USB enabled')
require(m.get('IDE-1-0') in (str(iso),'emptydrive'),'unexpected optical drive')
require(m.get('firmware','').lower()==mode,'firmware mismatch')
require(m.get('clipboard','disabled')=='disabled' and m.get('draganddrop','disabled')=='disabled','sharing enabled')
if action in ('start','gui'):
    require(m['VMState']=='poweroff','VM already active')
    if m['IDE-1-0']==str(iso): check_iso()
    print(vb('startvm',machine,'--type','gui' if action=='gui' else 'headless'))
elif action=='screen':
    vb('controlvm',machine,'screenshotpng',folder/'screen.png')
elif action=='key':
    vb('controlvm',machine,'keyboardputscancode',*sys.argv[3:])
elif action=='stop':
    require(m['VMState']=='running','VM inactive')
    vb('controlvm',machine,'poweroff')
elif action in ('insert','eject'):
    require(m['VMState']=='poweroff','stop lab first')
    if action=='insert': check_iso()
    attach(1,0,'dvddrive',iso if action=='insert' else 'emptydrive')
elif action=='status': print(m['VMState'],m.get('firmware'))
else: raise SystemExit('unknown action')

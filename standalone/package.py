"""Build a local Chimera package. Never add game files or personal settings."""
import json,re,sys,zipfile
from pathlib import Path
src=Path(__file__).resolve().parent
root=src.parent
def config():
    cfg=json.loads((src/'waterbox.config').read_text())
    cfg.update(version='0.7.1',coreName='VC3 ZIP + CHD')
    v=cfg['video']
    v.pop('virtualWidth');v.pop('virtualHeight')
    v.update(width=8960,height=3840)
    ctl=cfg['input']
    ctl['axes'] += [dict(a,name=a['name'].replace('P1','P2'),header=a['header'].lower()) for a in ctl['axes']]
    ctl['buttons'] += [b.replace('P1','P2') for b in ctl['buttons']]+['P1 Turbo','P2 Turbo','Fast Forward']
    ctl['mnemonics'].update({'Turbo':'U','Fast Forward':'F'})
    settings=cfg['settings']
    source=(root/'../source/runtime/src/settings.cpp').read_text(encoding='utf8')
    keys='res_scale widescreen wide_hud anisotropic smaa haze arcade_timing gamma contrast brightness crosshair crosshair_style crosshair_color_p1 crosshair_color_p2 crosshair_size freeplay difficulty_preset difficulty life collision gun_looseness advertise_sound region cheat_ammo cheat_lives cheat_slowmo cheat_final cheat_turbo cheat_fast_forward cheat_weapon'
    for name in keys.split():
        row=source.split('    {"'+name+'", ',1)[1].split('\n    {"',1)[0]
        group,title=re.match(r'[^,]+, "([^"]+)", "([^"]+)"',row).groups()
        pairs,default=re.search(r'(\{\{.*?\}\}),\s*"([^"]*)"\}',row,re.S).groups()
        labels=dict(re.findall(r'\{"([^"]+)", "([^"]+)"\}',pairs))
        if name in ('widescreen','res_scale'):labels.pop('auto')
        default=dict(res_scale='1',widescreen='0',freeplay='1',difficulty_preset='custom').get(name,default)
        assert default in labels,(name,labels,default)
        if group=='Cheats':group='Game / Cheats'
        if name in ('difficulty','life','collision','gun_looseness'):title+=' (Custom)'
        settings.append(dict(name=name,display=group+' - '+title,type='enum',options=list(labels),optionLabels=labels,default=default))
    for opt in settings:
        if opt['name'] in ('difficulty','life','collision','gun_looseness'):
            opt['exposedWhen']={'setting':'difficulty_preset','is':'custom'}
    return cfg

def package(dest):
    slots=[];texts={}
    for slot,name in [('pic','vcop3.zip'),('disc','gdx-0003b.chd')]:
        slots.append(dict(id=slot,title='slot.'+slot,min=1,max=1,formats=[name.split('.')[-1]]))
        texts['slot.'+slot]=name
    for player in ['p1','p2']:
        slot='cursor_'+player
        slots.append(dict(id=slot,title='slot.'+slot,min=0,max=1,formats=['png','bmp','jpg','tga','gif']))
        texts['slot.'+slot]=player.upper()+' custom crosshair (optional)'
    cfg=config()
    for opt in cfg['settings']:
        if 'display' not in opt:continue
        key='option.'+opt['name']
        texts[key]=opt['display']
        opt['display']=key
        for value,label in opt['optionLabels'].items():
            k=key+'.'+value
            texts[k]=label
            opt['optionLabels'][value]=k
    files={'waterbox.config':json.dumps(cfg).encode(),'file_slots.json':json.dumps(dict(slots=slots)).encode(),
           'languages/en.json':json.dumps(dict(texts=texts)).encode(),'JSMN.txt':(root/'../kit/extern/chimera-common-minibox/extern/jsmn/LICENSE').read_bytes(),
           'default_keybinds.json':(src/'default_keybinds.json').read_bytes(),'LICENSES.md':(src/'LICENSES.md').read_bytes(),
           'core.wbx':(root/'build/standalone/core.wbx').read_bytes()}
    for f in (root/'build/deps/libchdr').glob('LICENSE*'):files['libchdr/'+f.name]=f.read_bytes()
    with zipfile.ZipFile(dest,'w') as z:
        for name,data in files.items():z.writestr(zipfile.ZipInfo(name),data,compress_type=zipfile.ZIP_DEFLATED)
if __name__=='__main__':package(sys.argv[1])

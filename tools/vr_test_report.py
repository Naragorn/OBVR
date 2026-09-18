import argparse
import json
import re
from pathlib import Path

SCHEMA = 20
EXPECTED = '000FFFFF'
TARGET_EXPECTED = '00055555'

def bmp_rgb_pixels(path):
    try:
        data = path.read_bytes()
        if data[:2] != b'BM' or len(data) < 54:
            return None
        offset = int.from_bytes(data[10:14], 'little')
        width = abs(int.from_bytes(data[18:22], 'little', signed=True))
        height = abs(int.from_bytes(data[22:26], 'little', signed=True))
        bits = int.from_bytes(data[28:30], 'little')
        if not width or not height or bits not in (24, 32):
            return None
        stride = ((width * bits + 31) // 32) * 4
        if offset < 54 or offset + stride * height > len(data):
            return None
        bpp = bits // 8
        return [(data[offset+y*stride+x*bpp+2], data[offset+y*stride+x*bpp+1], data[offset+y*stride+x*bpp]) for y in range(height) for x in range(width)]
    except OSError:
        return None

def diagnostic_pixel_count(path):
    pixels = bmp_rgb_pixels(path)
    return None if pixels is None else sum(max(rgb) >= 96 and max(rgb)-min(rgb) >= 64 for rgb in pixels)

def valid_bmp(path):
    try: return path.is_file() and path.stat().st_size > 54 and path.read_bytes()[:2] == b'BM'
    except OSError: return False

def evaluate(log, artifact_dir):
    root=Path(artifact_dir); errors=[]
    try:
        runner=json.loads((root/'runner.json').read_text(encoding='utf-8-sig'))
        if not isinstance(runner,dict) or runner.get('reason')!='finished' or runner.get('gameConfigRestored') is not True or runner.get('modConfigRestored') is not True or type(runner.get('pid')) is not int or runner['pid']<=0: errors.append('Runner did not finish with an owned process and both configs restored')
    except (OSError,ValueError): errors.append('Missing or invalid runner evidence')
    starts=re.findall(rf'VRTEST enabled schema={SCHEMA} [^\r\n]* mode=(full|water)(?:\s|$)',log)
    if len(starts)!=1: errors.append(f'Expected exactly one schema-{SCHEMA} suite start')
    water_only=starts==['water']
    for marker in ('VRTEST startup-cursor status=pass',r'VRTEST startup-reticle status=pass sourceVisible=(?:0|-2)(?:\s|$)','VRTEST world ready'):
        if len(re.findall(marker,log))!=1: errors.append('Startup/world evidence missing or duplicated')
    water=re.findall(r'VRTEST water-sweep status=(\w+) projection=(engine|capture-reuse|reprojected) diagnostic=(0|1) views=(\d+) images=(\d+) matrices=(\d+) imageMask=([0-9A-F]+) matrixMask=([0-9A-F]+) reuseMask=([0-9A-F]+) fixedCaptureMask=([0-9A-F]+) normalProjectionMask=([0-9A-F]+) blendDrawMask=([0-9A-F]+) diagnosticDrawMask=([0-9A-F]+) targetMasks=([0-9A-F]+),([0-9A-F]+),([0-9A-F]+) targetStatus=(\w+)',log)
    valid={
      ('pass','engine','0','5','20','0',EXPECTED,'00000000','00000000','00000000','00000000','00000000','00000000','00000000','00000000','00000000','pass'),
      ('pass','capture-reuse','1','5','20','20',EXPECTED,EXPECTED,EXPECTED,EXPECTED,EXPECTED,EXPECTED,EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,'pass'),
      ('pass','reprojected','1','5','20','20',EXPECTED,EXPECTED,'00000000',EXPECTED,EXPECTED,EXPECTED,EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,'pass'),
      ('pass','capture-reuse','0','5','20','20',EXPECTED,EXPECTED,EXPECTED,EXPECTED,EXPECTED,EXPECTED,'00000000',TARGET_EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,'pass'),
      ('pass','reprojected','0','5','20','20',EXPECTED,EXPECTED,'00000000',EXPECTED,EXPECTED,EXPECTED,'00000000',TARGET_EXPECTED,TARGET_EXPECTED,TARGET_EXPECTED,'pass')}
    if len(water)!=1 or water[0] not in valid: errors.append('Water sweep evidence missing, duplicate or incomplete')
    projection=water[0][1] if len(water)==1 else None
    diagnostic=water[0][2]=='1' if len(water)==1 else False
    diagnostic_counts=[]; targets=[[],[],[]]
    for view in range(5):
      for step in (10,30):
       for eye in ('L','R'):
        path=root/f'OBVR-VRTest-water-view-{view}-step-{step}-{eye}.bmp'
        if not valid_bmp(path): errors.append(f'Water view {view} step {step}: missing or invalid {eye} image')
        elif diagnostic:
         count=diagnostic_pixel_count(path); diagnostic_counts.append(count)
         if count is None or count<64: errors.append(f'Water view {view} step {step} {eye}: no measurable reflection coverage')
       if projection in ('capture-reuse','reprojected'):
        for slot in range(3):
         pixels=bmp_rgb_pixels(root/f'OBVR-VRTest-water-target-view-{view}-step-{step}-slot-{slot}.bmp')
         if pixels is None: errors.append(f'Water reflection target {view} step {step} slot {slot}: missing or invalid image')
         else:
          values=bytes(channel for rgb in pixels for channel in rgb)
          if not values or max(values)-min(values)<12: errors.append(f'Water reflection target {view} step {step} slot {slot}: visually flat')
          targets[slot].append(values)
    if projection in ('capture-reuse','reprojected'):
     for slot,payloads in enumerate(targets):
      if len(payloads)==10:
       first,last=payloads[0],payloads[-1]
       if len(first)!=len(last) or not first: errors.append(f'Water reflection slot {slot} has inconsistent pixel payloads')
       elif sum(abs(a-b) for a,b in zip(first,last))/len(first)>5.0: errors.append(f'Water reflection capture slot {slot} moved with continuous HMD yaw')
    visual=None
    # Optional user screenshots are checked by the dedicated pixel oracle.
    # Existing fixture artifacts have no ScreenShot*.bmp files, so their
    # schema remains unchanged.
    if list(root.glob('ScreenShot*.bmp')):
     try:
      from water_visual_harness import analyze_screenshots
     except ImportError:
      import importlib.util
      spec=importlib.util.spec_from_file_location('water_visual_harness',Path(__file__).with_name('water_visual_harness.py'))
      module=importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
      analyze_screenshots=module.analyze_screenshots
     visual=analyze_screenshots(root)
     if visual.get('status')!='pass': errors.append('Water screenshot visual-stability oracle failed: '+str(visual.get('reason','unknown')))
    if water_only:
     if re.findall(r'VRTEST finished status=(\w+) cases=(\d+)',log)!=[('pass','0')]: errors.append('Water-only suite did not finish successfully exactly once')
     result={'schema':SCHEMA,'mode':'water','status':'fail' if errors else 'pass','scope':'HMD yaw sweep with RGB reflection-coverage diagnostic','diagnosticPixels':diagnostic_counts,'water':water,'errors':errors}
     if visual is not None: result['visual']=visual
     return result
    result={'schema':SCHEMA,'mode':'full','status':'fail' if errors else 'pass','water':water,'errors':errors}
    if visual is not None: result['visual']=visual
    return result

if __name__=='__main__':
 parser=argparse.ArgumentParser(); parser.add_argument('directory',type=Path); args=parser.parse_args()
 result=evaluate((args.directory/'OBVR.log').read_text(encoding='utf-8',errors='replace'),args.directory)
 (args.directory/'report.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8'); print(json.dumps(result,indent=2)); raise SystemExit(0 if result['status']=='pass' else 1)


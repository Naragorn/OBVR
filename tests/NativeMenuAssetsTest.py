"""Validate engine XML structure after substituting Oblivion's built-in entities."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[1]
def parse(path):
    return ET.fromstring(re.sub(r'&(\w+);', lambda m: {'true':'1','false':'0','GenericMenu':'1011','no_click_past':'2'}.get(m[1],m[0]),path.read_text()))
base=ROOT/'assets/menus'
onboarding=parse(base/'generic/OBVR_Onboarding.xml')
settings=parse(base/'generic/OBVR_Settings.xml')
controls=parse(base/'generic/OBVR_Controls.xml')
assert sorted(int(x.text) for x in controls.iter('id'))==[9600,9601,9602]
assert controls.find('.//rect[@name="close"]/id').text=='9600'
for i in range(5):
    assert controls.find(f'.//text[@name="line{i}"]/string') is not None, f'line{i} missing'
assert controls.find('.//text[@name="line5"]') is None, 'five lines a page since 2026-10-21'
# The drawings: pic0..pic9, page 1 to 5, the right-hander's then the left-hander's
# (ui/NativeControlsCard.h: pic(2 * page + left-handed)), hidden until OBVR shows one,
# each one a DDS under assets/textures that tools/make-controls-drawings.py wrote.
# pic10..pic15 since 2026-10-22: the Index's on the pages that show the controllers
# (pages 1, 3 and 5), controls_{page}_{hand}_index.dds.
for i in range(16):
    pic=controls.find(f'.//image[@name="pic{i}"]')
    assert pic is not None, f'pic{i} missing'
    if i < 10:
        page, hand, kind = i // 2 + 1, ('right', 'left')[i % 2], ''
    else:
        page, hand, kind = (1, 3, 5)[(i - 10) // 2], ('right', 'left')[i % 2], '_index'
    name=pic.findtext('filename').strip()
    assert name==f'Menus\\OBVR\\controls_{page}_{hand}{kind}.dds', name
    assert pic.findtext('alpha').strip()=='0', f'pic{i} starts hidden'
    dds=ROOT/'assets/textures'/name.replace('\\','/')
    assert dds.is_file(), f'{dds} missing'
    assert dds.read_bytes()[:4]==b'DDS ', f'{dds} is not a DDS'
assert controls.find('.//image[@name="pic16"]') is None
for txt in controls.iter('text'):
    for channel in ['red','green','blue']:
        trait=txt.find(channel)
        assert trait is not None and len(trait)==0, 'Text color must never change on hover'
print('Controls card: IDs 9600-9602, five lines, sixteen drawings with their DDS, steady colours verified')
assert sorted(int(x.text) for x in onboarding.iter('id'))==[9101,9102]
assert onboarding.find('.//text[@name="title"]/string').text.strip()=='Welcome to Cyrodiil'
motion = onboarding.find('.//rect[@name="motion"]/text[@name="description"]/string')
assert motion.text.strip() == 'Play with your hands.', 'Full VR describes how to play in one line'
assert 'Decide later' not in (base/'generic/OBVR_Onboarding.xml').read_text()
expected=[9201,9202,9203,9204,9205,9299]+list(range(9300,9321))
assert sorted(int(x.text) for x in settings.iter('id'))==sorted(expected)
assert settings.find('.//rect[@name="close"]/id').text=='9299'
reset=settings.find('.//rect[@name="reset"]')
assert reset is not None
assert reset.find('id').text=='9203'
assert reset.find('target').text.strip()=='0'
assert reset.find('locus').text.strip()=='1'
assert reset.find('alpha').text=='110'
assert reset.find('text[@name="label"]/string').text=='Reset'
undo=settings.find('.//rect[@name="undo"]')
assert undo is not None and undo.find('id').text=='9205'
assert undo.find('target').text.strip()=='0' and undo.find('alpha').text=='110'
assert undo.find('text[@name="label"]/string').text=='Undo'
bottom=[settings.find(f'.//rect[@name="{name}"]') for name in ['previous','next','reset','undo','close']]
bottom_bounds=[]
for button in bottom:
    x=int(button.findtext('x'))
    y=int(button.findtext('y'))
    width=int(button.findtext('width'))
    height=int(button.findtext('height'))
    assert 0 <= x and x+width <= 900 and 0 <= y and y+height <= 660
    bottom_bounds.append((x,y,width,height))
for index,left in enumerate(bottom_bounds):
    for right in bottom_bounds[index+1:]:
        assert left[0]+left[2] <= right[0] or right[0]+right[2] <= left[0]
print('Reset and Undo buttons: IDs 9203 and 9205, initial disabled traits, labels, and bottom layout verified')
for i in range(7):
    row=settings.find(f'.//rect[@name="row{i}"]')
    for name in ['label','value','restart']:
        assert row.find(f'text[@name="{name}"]/string') is not None
for root in [onboarding,settings]:
    for txt in root.iter('text'):
        for channel in ['red','green','blue']:
            trait=txt.find(channel)
            assert trait is not None and len(trait)==0, 'Text color must never change on hover'
    for inc in root.iter('include'):
        name=inc.attrib['src']
        if name=='generic_background.xml': continue # supplied by the game
        assert (base/'prefabs'/name).is_file(),name
highlight=parse(base/'prefabs/OBVR/button_highlight.xml')
assert highlight.find('visible/copy').attrib['trait']=='mouseover'
assert {x.text.strip() for x in highlight.iter('filename')}=={'Menus\\Dialog\\dialog_selection_full.dds','Menus\\Dialog\\dialog_selection_cut.dds'}
print('Native XML: IDs, row bindings, includes, static text colors and hover textures verified')

# Height alone crops Oblivion image textures. Preserve the full 64px native
# highlight at the chosen zoom, with the cap on the same baseline.
for piece in highlight.iter('image'):
    assert float(piece.findtext('height')) == 64 * float(piece.findtext('zoom')) / 100
assert float(highlight.find('image/width').text) == 104 * float(highlight.findtext('zoom')) / 100
assert highlight.find('image/y/copy').attrib == {'src':'parent()','trait':'y'}
for root in [onboarding,settings]:
    for rect in root.iter('rect'):
        if any(i.attrib['src']=='OBVR/button_highlight.xml' for i in rect.findall('include')):
            assert float(highlight.findtext('y')) + float(highlight.findtext('height')) <= float(rect.findtext('height'))
print('Highlight: full native texture height, cap alignment and all button bounds verified')

assert onboarding.find('.//rect[@name="classic"]/text[@name="heading"]/string').text=="Vanilla VR"
assert onboarding.find('.//rect[@name="motion"]/text[@name="heading"]/string').text=="Full VR"

# The update notice: one OK, which is the closing ID the host opens it with.
update=parse(base/'generic/OBVR_Update.xml')
assert sorted(int(x.text) for x in update.iter('id'))==[9401]
assert update.find('.//rect[@name="ok"]/target').text.strip()=='1'
assert update.find('.//text[@name="message"]/string/copy').attrib=={'src':'OBVRUpdate','trait':'user0'}
for inc in update.iter('include'):
    name=inc.attrib['src']
    if name=='generic_background.xml': continue
    assert (base/'prefabs'/name).is_file(),name
for txt in update.iter('text'):
    for channel in ['red','green','blue']:
        trait=txt.find(channel)
        assert trait is not None and len(trait)==0
print('Update notice XML: OK button 9401, message bound to user0, includes present')

# The adjust-hands guide: three buttons and the hidden closing ID 9500, every
# word bound to the menu's user traits so OBVR can write both pages.
adjust=parse(base/'generic/OBVR_AdjustHands.xml')
assert sorted(int(x.text) for x in adjust.iter('id'))==[9500,9501,9502,9503]
for name in ['primary','secondary','reset']:
    assert adjust.find('.//rect[@name="%s"]/target' % name).text.strip()=='1'
assert adjust.find('.//text[@name="title"]/string/copy').attrib=={'src':'OBVRAdjustHands','trait':'user0'}
assert adjust.find('.//text[@name="message"]/string/copy').attrib=={'src':'OBVRAdjustHands','trait':'user1'}
# The measure page's T-pose drawing (ui/FirstStart.h FirstStartText::picture, 2026-10-22): the
# picture and the narrow message beside it hidden until OBVR shows them; the wide message shown.
tpose=adjust.find('.//image[@name="tpose"]')
assert tpose is not None and tpose.findtext('filename').strip()=='Menus\\OBVR\\tpose.dds'
assert tpose.findtext('alpha').strip()=='0', 'the T-pose drawing starts hidden'
assert (ROOT/'assets/textures/Menus/OBVR/tpose.dds').read_bytes()[:4]==b'DDS '
# The welcome page's mark, in the same place.
logo=adjust.find('.//image[@name="logo"]')
assert logo is not None and logo.findtext('filename').strip()=='Menus\\OBVR\\logo.dds'
assert logo.findtext('alpha').strip()=='0', 'the mark starts hidden'
assert int(logo.findtext('x'))+int(logo.findtext('width'))//2==360, 'in the window\'s middle (720 wide)'
assert int(logo.findtext('y'))+int(logo.findtext('height'))<=345, 'above the buttons'
# The welcome page laid out round the middle: user5 moves the first button and its label to the
# centre over the disabled second button; 0 leaves them where every other page has them.
assert adjust.findtext('user5').strip()=='0'
assert adjust.findtext('user6', '').strip()=='0', 'guide sections start hidden'
for index, trait in enumerate(['user7','user1','user8','user9','user10','user11']):
    tile=adjust.find(f'.//text[@name="guide{index}"]')
    assert tile is not None, f'missing guide line {index}'
    assert tile.find('string/copy').get('trait')==trait
    assert tile.find('alpha/copy').get('trait')=='user6'
    assert tile.find('x/sub').get('trait')=='width'
    assert int(tile.findtext('font'))==(1 if index in (0,3) else 3)
for root in [adjust,controls,onboarding,settings]:
    assert root.find('.//text[@name="title"]/x/sub').get('trait')=='width'
def _ops(tile):
    return [(e.tag,(e.text or '').strip(),e.attrib.get('trait')) for e in tile]
assert _ops(adjust.find('.//text[@name="title"]/x'))==[('copy','720',None),('sub','','width'),('div','2',None)]
assert _ops(adjust.find('.//rect[@name="primary"]/x'))==[('copy','224',None),('mul','','user5'),('add','36',None)]
assert _ops(adjust.find('.//rect[@name="primary"]/text[@name="label"]/x'))==[('copy','200',None),('sub','','width'),('div','2',None)]
assert adjust.findtext('user12','').strip()=='0', 'standalone windows keep three columns'
assert _ops(adjust.find('.//rect[@name="secondary"]/x'))==[('copy','224',None),('mul','','user12'),('add','260',None)]
for name in ['classic','motion']:
    assert onboarding.find(f'.//rect[@name="{name}"]/text[@name="detail"]/string') is not None

assert (ROOT/'assets/textures/Menus/OBVR/logo.dds').read_bytes()[:4]==b'DDS '
narrow=adjust.find('.//text[@name="messagenarrow"]')
assert narrow is not None and narrow.find('string/copy').attrib=={'src':'OBVRAdjustHands','trait':'user1'}
assert narrow.findtext('alpha').strip()=='0', 'the narrow message starts hidden'
assert int(narrow.findtext('x'))+int(narrow.findtext('wrapwidth'))<int(tpose.findtext('x')), 'the narrow message stops before the drawing'

for name,trait in [('primary','user2'),('secondary','user3'),('reset','user4')]:
    assert adjust.find('.//rect[@name="%s"]/text[@name="label"]/string/copy' % name).attrib=={'src':'OBVRAdjustHands','trait':trait}
for inc in adjust.iter('include'):
    name=inc.attrib['src']
    if name=='generic_background.xml': continue
    assert (base/'prefabs'/name).is_file(),name
print('Adjust-hands XML: buttons 9501-9503, closing ID 9500, words bound to user0-user4')

# Every button's label on one line (Nadi, 2026-10-22: "im onboarding sind texte oft größer als
# buttons" - the comfort page's "Reset to default" and "Continue" wrapped out of their buttons in
# the first-start pictures). Font 3 measured on the cards and the settings window, 2026-10-22: a
# 62-character line wraps at 688 and "Continue" at 85, "Previous" fits 102 - so at most 12.5
# units a character, taken as the bound. The labels set at run time are listed with the longest
# word each button is given (ui/NativeControlsCard.h, ui/FirstStart.h, NativeMenuPrototype.cpp).
CHAR=12.5
runtime={('OBVR_Settings.xml','close'):['Close','Continue'],('OBVR_Settings.xml','back'):['Back'],
         ('OBVR_Controls.xml','primary'):['Next','Start over'],('OBVR_Controls.xml','secondary'):['Close'],
         ('OBVR_AdjustHands.xml','primary'):['Next','Right','Keep','Start','Keep seated','Skip'],
         ('OBVR_AdjustHands.xml','secondary'):['Skip','Left','Try again','Later','Cancel',"I'm seated",'Back'],
         ('OBVR_AdjustHands.xml','reset'):['Skip','Reset']}
for path in sorted((base/'generic').glob('OBVR_*.xml')):
    root=parse(path)
    for rect in root.iter('rect'):
        if rect.find('id') is None or rect.find('width') is None:
            continue
        label=rect.find('text[@name="label"]')
        if label is None:
            continue
        wrap=float(label.findtext('wrapwidth'))
        assert wrap<=float(rect.findtext('width')), f'{path.name} {rect.get("name")}: the label wraps wider than its button'
        words=runtime.get((path.name,rect.get('name')))
        text=(label.findtext('string') or '').strip()
        if words is None:
            assert len(label.find('string'))==0, f'{path.name} {rect.get("name")}: a label set at run time is not listed'
            words=[text]
        for word in words:
            assert len(word)*CHAR<=wrap, f'{path.name} {rect.get("name")}: "{word}" ({len(word)*CHAR:.0f}) does not fit {wrap:.0f}'
print('Button labels: every one fits its button on one line')

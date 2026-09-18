import importlib.util
import json
import struct
import tempfile
import unittest
from pathlib import Path

spec=importlib.util.spec_from_file_location("report",Path(__file__).parents[1]/"tools/vr_test_report.py")
report=importlib.util.module_from_spec(spec); spec.loader.exec_module(report)

def bmp(color=(255,0,0), varied=False):
    width=height=8; stride=24; pixels=bytearray(stride*height)
    for y in range(height):
        for x in range(width):
            r,g,b=(20,100,200) if varied and (x+y)%2 else color
            pixels[y*stride+x*3:y*stride+x*3+3]=bytes((b,g,r))
    h=bytearray(54); h[:2]=b"BM"; h[2:6]=struct.pack("<I",54+len(pixels)); h[10:14]=struct.pack("<I",54); h[14:18]=struct.pack("<I",40); h[18:22]=struct.pack("<I",width); h[22:26]=struct.pack("<I",height); h[26:28]=struct.pack("<H",1); h[28:30]=struct.pack("<H",24)
    return bytes(h+pixels)

def log():
 return "VRTEST enabled schema=20 synthetic mode=water\nVRTEST startup-reticle status=pass sourceVisible=0\nVRTEST startup-cursor status=pass\nVRTEST world ready\nVRTEST water-sweep status=pass projection=capture-reuse diagnostic=1 views=5 images=20 matrices=20 imageMask=000FFFFF matrixMask=000FFFFF reuseMask=000FFFFF fixedCaptureMask=000FFFFF normalProjectionMask=000FFFFF blendDrawMask=000FFFFF diagnosticDrawMask=000FFFFF targetMasks=00055555,00055555,00055555 targetStatus=pass\nVRTEST finished status=pass cases=0\n"

class ReportTest(unittest.TestCase):
 def fixture(self,root):
  (root/"runner.json").write_text(json.dumps({"reason":"finished","pid":1,"gameConfigRestored":True,"modConfigRestored":True}))
  for view in range(5):
   for step in (10,30):
    for eye in "LR": (root/f"OBVR-VRTest-water-view-{view}-step-{step}-{eye}.bmp").write_bytes(bmp())
    for slot in range(3): (root/f"OBVR-VRTest-water-target-view-{view}-step-{step}-slot-{slot}.bmp").write_bytes(bmp((50,5,1),True))
 def test_coverage_and_target_failure_paths(self):
  with tempfile.TemporaryDirectory() as d:
   root=Path(d); self.fixture(root)
   self.assertEqual(report.evaluate(log(),root)["status"],"pass")
   self.assertEqual(report.diagnostic_pixel_count(root/"OBVR-VRTest-water-view-0-step-10-L.bmp"),64)
   self.assertEqual(report.evaluate(log().replace("diagnosticDrawMask=000FFFFF","diagnosticDrawMask=0000FFFF"),root)["status"],"fail")
   (root/"OBVR-VRTest-water-view-0-step-10-L.bmp").write_bytes(bmp((0,0,0)))
   self.assertEqual(report.evaluate(log(),root)["status"],"fail")
   self.fixture(root); (root/"OBVR-VRTest-water-target-view-0-step-10-slot-0.bmp").write_bytes(bmp((0,0,0)))
   self.assertEqual(report.evaluate(log(),root)["status"],"fail")
   self.fixture(root); (root/"OBVR-VRTest-water-target-view-0-step-10-slot-0.bmp").unlink()
   self.fixture(root)
   for index in range(1,5): (root/f"ScreenShot{index}.bmp").write_bytes(bmp())
   visual_result=report.evaluate(log(),root)
   self.assertIn("visual",visual_result)
   self.assertEqual(visual_result["visual"]["status"],"unavailable")
   self.assertEqual(visual_result["status"],"fail")
   self.assertEqual(report.evaluate(log(),root)["status"],"fail")

if __name__=="__main__": unittest.main()

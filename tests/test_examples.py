"""User-facing workflows run from their documented command entry points."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


class RunnableExamples(unittest.TestCase):
    def test_image_frame_example_reconstructs_all_64_frames(self):
        result=subprocess.run([sys.executable,str(ROOT/'examples/image_frames.py')],
                              check=True,capture_output=True,text=True)
        report=json.loads(result.stdout)
        self.assertTrue(report['all_frames_exact'])
        self.assertEqual(report['frames'],64)
        self.assertEqual(report['placements'],63)
        self.assertEqual(report['unique_assets'],1)
        self.assertLess(report['output_pixels'],report['original_pixels']/10)

    def test_audio_and_firmware_examples_produce_meaningful_reports(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            for example in ('audio_workflow','firmware_workflow'):
                subprocess.run([sys.executable,str(ROOT/'examples'/(example+'.py')),
                                '--output',str(root/example)],check=True,capture_output=True,text=True)
            audio=json.loads((root/'audio_workflow/comparison.json').read_text())
            self.assertAlmostEqual(audio['level_delta_db'],-6.020599913,places=5)
            firmware=json.loads((root/'firmware_workflow/analysis.json').read_text())
            self.assertTrue(firmware['trace']['matched'])
            self.assertEqual([row['address'] for row in firmware['listing']],[256,257,258])

    def test_custom_backend_example_and_firmware_cli(self):
        result=subprocess.run([sys.executable,str(ROOT/'examples/custom_chip.py')],
                              check=True,capture_output=True,text=True)
        self.assertEqual(result.stdout.splitlines(),['0100: nop','0102: literal 42','0106: nop'])
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);source=root/'words.bin';source.write_bytes(b'\x00\x01\x00\x02')
            subprocess.run([sys.executable,'-m','dsp_lab','firmware','words',str(source),
                            '--storage-bytes','2','--payload-bits','12','--byteorder','big',
                            '--output',str(root/'words.json')],check=True,capture_output=True)
            self.assertEqual(json.loads((root/'words.json').read_text())['words'],[1,2])
            refused=subprocess.run([sys.executable,'-m','dsp_lab','firmware','words',str(source),
                            '--storage-bytes','2','--payload-bits','12','--byteorder','big',
                            '--output',str(source)],capture_output=True)
            self.assertNotEqual(refused.returncode,0)
            self.assertEqual(source.read_bytes(),b'\x00\x01\x00\x02')


if __name__=='__main__':unittest.main()

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class Launch(unittest.TestCase):
    def test_launch_from_root(self):
        with tempfile.TemporaryDirectory(prefix='Mac OS 9 ') as tmp:
            state = Path(tmp)
            wrapper = state/'launch'
            shutil.copy('mol/launch', wrapper)
            fake = state/'session'
            fake.write_text('#!/bin/sh\nprintf "%s\\n" "$@" >"$STATE/argv"\necho test >&2\nexit 37\n')
            fake.chmod(0o700)
            disk = state/'MacHD.img'
            disk.write_bytes(b'keep')
            result = subprocess.run([wrapper], cwd='/', env=dict(os.environ, STATE=tmp))
            self.assertEqual(result.returncode, 37)
            self.assertEqual((state/'argv').read_text().splitlines(), ['boot'])
            self.assertEqual(disk.read_bytes(), b'keep')
            log = state/'launch.log'
            self.assertIn('test', log.read_text())
            self.assertEqual(log.stat().st_mode & 0o777, 0o600)

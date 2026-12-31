import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(shutil.which('hformat') and shutil.which('hmount'), 'requires hfsutils')
class Share(unittest.TestCase):
    def test_create_push_ls_pull_and_session(self):
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp)
            env = dict(os.environ, STATE=str(state))
            subprocess.run(['mol/share', 'create', '--size-mib', '2'], env=env, check=True)
            src = state / 'hello.txt'
            src.write_text('Hello from Linux host\n')
            subprocess.run(['mol/share', 'push', str(src)], env=env, check=True)
            listing = subprocess.check_output(['mol/share', 'ls'], env=env, text=True)
            self.assertIn('hello.txt', listing)
            dst = state / 'out.txt'
            subprocess.run(['mol/share', 'pull', 'hello.txt', str(dst)], env=env, check=True)
            self.assertEqual(dst.read_text(), 'Hello from Linux host\n')

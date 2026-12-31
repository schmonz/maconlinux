import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class Probe(unittest.TestCase):
    def failure(self, path, *messages):
        result = subprocess.run([Path(os.environ['STATE'])/'probe', path],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        for message in messages:
            self.assertIn(message, result.stderr)

    def test_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.failure(Path(tmp)/'absent', 'open', 'ENOENT')

    @unittest.skipIf(os.getuid() == 0, 'test requires ordinary user')
    def test_permission(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'denied'
            path.touch(mode=0)
            self.failure(path, 'open', 'EACCES')

    def test_not_kvm(self):
        self.failure('/dev/null', 'KVM_GET_API_VERSION')

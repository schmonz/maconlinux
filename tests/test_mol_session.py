import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class Session(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix='mol test ')
        self.addCleanup(tmp.cleanup)
        self.state = Path(tmp.name)
        self.disk = self.state/'MacHD.img'
        self.stage = self.state/'stage'
        self.config = self.stage/'config'
        self.config.mkdir(parents=True)
        self.bin = self.stage/'lib/bin'
        self.bin.mkdir(parents=True)
        self.called = self.state/'called'
        self.script(self.state/'probe', 'exit 0')
        self.script(self.bin/'mol', 'echo "$@" > ../called')
        self.script(self.bin/'molrcget', """
case "$2" in
blkdev) sed -n 's/^blkdev: //p' config/session.map ;;
boot_method) echo newworld ;;
ram_size) echo 128 ;;
blkdev_mol) echo "$EXTRA" ;;
esac
""")
        self.assertEqual(self.mode('create'), 0)

    def script(self, file, code):
        file.write_text('#!/bin/sh\n' + code + '\n')
        file.chmod(0o700)

    def mode(self, mode, extra=''):
        result = subprocess.run(['mol/session', mode], capture_output=True,
                                env=dict(os.environ, STATE=str(self.state), EXTRA=extra))
        return result.returncode

    def test_exclusive(self):
        self.assertEqual(self.disk.stat().st_size, 2**31)
        self.disk.write_bytes(b'keep')
        self.assertNotEqual(self.mode('create'), 0)
        self.assertEqual(self.disk.read_bytes(), b'keep')

    def test_devices(self):
        self.assertNotEqual(self.mode('install'), 0)
        (self.state/'Install.iso').write_bytes(b'cd')
        self.assertEqual(self.mode('install'), 0)
        self.assertEqual(self.called.read_text().strip(), '--newworld --cdboot')
        cfg = self.config/'session.map'
        self.assertIn('blkdev: ../Install.iso -ro -cd -cdboot', cfg.read_text())
        self.assertEqual(self.mode('boot'), 0)
        self.assertEqual(self.called.read_text().strip(), '--newworld')
        self.assertEqual([s for s in cfg.read_text().splitlines() if s.startswith('blkdev:')],
                         ['blkdev: ../MacHD.img -rw -force -whole'])

    def reject(self, extra=''):
        self.assertNotEqual(self.mode('boot', extra), 0)
        self.assertFalse(self.called.exists())

    def test_overrides(self):
        for line in ['blkdev: /dev/sda -rw', 'include nested']:
            (self.config/'session.map').write_text(line)
            self.reject()

    def test_alias(self):
        self.disk.unlink()
        self.disk.symlink_to('/dev/null')
        self.reject()

    def test_failed_probe(self):
        self.script(self.state/'probe', 'exit 1')
        self.reject()

    def test_hidden_driver_disk(self):
        self.reject('/dev/sda -rw')

    def test_qcow_is_not_a_raw_disk(self):
        with self.disk.open('r+b') as image:
            image.write(b'QFI\xfb')
        self.reject()

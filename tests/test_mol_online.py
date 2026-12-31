import runpy
import shutil
import socket
import struct
import tempfile
import unittest
from pathlib import Path


class Online(unittest.TestCase):
    def test_profile_is_opt_in(self):
        mod = runpy.run_path('mol/session')
        with tempfile.TemporaryDirectory() as root:
            stage = Path(root)
            (stage/'config').mkdir()
            cfg = stage/'config/session.map'
            mod['prepare'](stage, False, True)
            self.assertIn("ram_size: 160", (stage/"config/molrc.sys").read_text())
            self.assertEqual(cfg.read_text().splitlines()[1:], [
                'netdev: user -slirp nodhcp', 'osi_enet_driver: drivers/enet.nw'])
            mod['prepare'](stage, False)
            self.assertNotIn('netdev', cfg.read_text())
            with self.assertRaises(SystemExit):
                mod['prepare'](stage, True, True)

    @unittest.skipUnless(shutil.which('slirp4netns'), 'requires slirp4netns')
    def test_gateway_arp(self):
        mod = runpy.run_path('mol/session')
        with mod['ethernet'](Path(shutil.which('slirp4netns'))) as sock:
            mac = bytes.fromhex('525400123456')
            gw = socket.inet_aton('10.0.2.2')
            addr = socket.inet_aton('10.0.2.15')
            request = (b'\xff'*6 + mac + bytes.fromhex('08060001080006040001')
                       + mac + addr + bytes(6) + gw)
            sock.settimeout(4)
            sock.send(request.ljust(60,b'\0'))
            reply = sock.recv(1514)
            self.assertEqual(reply[:6], mac)
            self.assertEqual(reply[20:22], struct.pack('!H',2))
            self.assertEqual(reply[28:32],gw)

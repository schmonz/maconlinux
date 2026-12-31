from pathlib import Path
import subprocess
import tempfile
import unittest


class Build(unittest.TestCase):
    def check(self, config, link):
        with tempfile.TemporaryDirectory() as tmp:
            cfg, log = Path(tmp)/'config', Path(tmp)/'link'
            cfg.write_text(config)
            log.write_text(link)
            return subprocess.run(['mol/build', '--check', cfg, log]).returncode

    def test_backend(self):
        self.assertEqual(self.check("CONFIG_KVM=y\n", "cc -o mol src/cpu/kvm/kvm.o\n"), 0)

    def test_native_module(self):
        self.assertNotEqual(self.check("CONFIG_MOL=y\n", "cc -o mol src/cpu/kvm/kvm.o\n"), 0)

    def test_boot_helper_only(self):
        self.assertNotEqual(self.check("CONFIG_KVM=y\n", "cc -o mol bootx/accel/kvm.o\n"), 0)

    def test_compile_only(self):
        self.assertNotEqual(self.check("CONFIG_KVM=y\n", "cc -c -o mol src/cpu/kvm/kvm.o\n"), 0)

    def test_link_map(self):
        self.assertEqual(self.check("CONFIG_KVM=y\n", Path("tests/mol-link.map").read_text()), 0)
        link = " ../obj-ppc/build/src/liballmol.a(kvm.o)\n 0x1002ad48 kvm_init\nOUTPUT(../obj-ppc/build/src/mol elf32-powerpc)\n"
        self.assertEqual(self.check("CONFIG_KVM=y\n", link), 0)
        self.assertNotEqual(self.check("CONFIG_KVM=y\n", link.replace('kvm_init', 'other')), 0)

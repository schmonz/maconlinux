import subprocess
import tempfile
import unittest


class Config(unittest.TestCase):
    keys = ['PPC_BOOK3S_32', 'VIRTUALIZATION', 'KVM', 'KVM_BOOK3S_32']

    def check(self, **values):
        with tempfile.NamedTemporaryFile('w') as config:
            for key, value in (dict.fromkeys(self.keys, 'y') | values).items():
                if value:
                    print(f'CONFIG_{key}={value}', file=config)
            config.flush()
            return subprocess.run(['mol/check-config', config.name],
                                  capture_output=True).returncode

    def test_built_in_or_module(self):
        self.assertEqual(self.check(), 0)
        self.assertEqual(self.check(KVM_BOOK3S_32='m'), 0)

    def test_guest_alone(self):
        self.assertEqual(self.check(**dict.fromkeys(self.keys), KVM_GUEST='y'), 1)

    def test_missing(self):
        for key in self.keys:
            self.assertEqual(self.check(**{key: None}), 1)

    def test_incompatible(self):
        for key in ['SMP', 'PTE_64BIT', 'CONTEXT_TRACKING_USER']:
            self.assertEqual(self.check(**{key: 'y'}), 1)

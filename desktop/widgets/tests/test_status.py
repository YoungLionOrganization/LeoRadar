import importlib.machinery
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

loader = importlib.machinery.SourceFileLoader("status", str(Path(__file__).resolve().parents[1] / "leoradar-widget-status"))
spec = importlib.util.spec_from_loader(loader.name, loader)
status = importlib.util.module_from_spec(spec)
loader.exec_module(status)


class StatusTests(unittest.TestCase):
    def test_freshness_privacy_and_validation(self):
        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, XDG_RUNTIME_DIR=directory):
            p = Path(directory) / "leoradar-widget-v1.json"
            payload = dict(schema=1, updatedMs=100000, devices=3, reachable=1, missed=1, unknown=1,
                           monitoring=True, scanning=False, rounds=4, nextSeconds=3,
                           averageLatencyMs=4.2, lastCompleteMs=99000, private="discard")
            def write():
                p.write_text(json.dumps(payload))
                p.chmod(0o600)
            write()
            self.assertNotIn("private", status.read_status(100000))
            self.assertIsNone(status.read_status(109000))
            p.chmod(0o644)
            self.assertIsNone(status.read_status(100000))
            payload["devices"] = 4
            write()
            self.assertIsNone(status.read_status(100000))
            p.unlink()
            p.symlink_to("/etc/passwd")
            self.assertIsNone(status.read_status(100000))


if __name__ == "__main__":
    unittest.main()

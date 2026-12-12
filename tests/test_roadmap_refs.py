"""Granular architecture reference contracts; no network or Qt required."""
import importlib.util
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "sync_roadmap_refs.py"
spec = importlib.util.spec_from_file_location("roadmap_refs", SCRIPT)
sync = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sync)

ARCH = "# Architecture\n\n## 1.0 Parent\n\nContract\n\n### 1.1 Child\n\nAcceptance\n"
ROAD = (
    "[the shared architecture preamble](ARCHITECTURE.md#L1-L1)\n"
    "- [ ] 1.0 Parent — [Architecture L1–L1](ARCHITECTURE.md#L1-L1)\n"
    "  - [ ] 1.1 Child — [Architecture L1–L1](ARCHITECTURE.md#L1-L1)\n"
)


class RoadmapReferenceTests(unittest.TestCase):
    def test_repository_references_are_current(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_exact_ranges_and_idempotence(self):
        output, count = sync.synchronize(ARCH, ROAD)
        self.assertEqual(count, 2)
        self.assertIn("ARCHITECTURE.md#L1-L2", output)
        self.assertIn("ARCHITECTURE.md#L3-L5", output)
        self.assertIn("ARCHITECTURE.md#L7-L9", output)
        self.assertEqual(sync.synchronize(ARCH, output), (output, 2))

    def test_invalid_roadmap(self):
        cases = [
            (ROAD.replace("- [ ] 1.0", "- [x] 1.0"), "parent checkbox"),
            (ROAD.replace("- [ ] 1.1", "- [x] 1.1"), "parent checkbox"),
            (ROAD.replace("1.1 Child", "1.2 Child"), "unknown or duplicate"),
            (ROAD + ROAD.splitlines()[-1] + "\n", "unknown or duplicate"),
            ("\n".join(ROAD.splitlines()[:-1]) + "\n", "missing roadmap IDs"),
            (ROAD.split("\n", 1)[1], "shared architecture preamble"),
        ]
        for road, error in cases:
            with self.subTest(error=error), self.assertRaisesRegex(ValueError, error):
                sync.synchronize(ARCH, road)

    def test_duplicate_architecture_id(self):
        with self.assertRaisesRegex(ValueError, "duplicate architecture ID"):
            sync.synchronize(ARCH + "\n### 1.1 Again\n", ROAD)


if __name__ == "__main__":
    unittest.main()

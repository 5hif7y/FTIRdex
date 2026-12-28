"""Exercise the real FTIR plotting entry point with generated spectra."""

import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from PIL import Image


SCRIPT = Path(__file__).resolve().parents[1] / "process_ftir.py"
DEFAULT_GROUPS = {
    "O-H": [3200, 3600],
    "C-H": [2800, 3000],
    "CO2": [2300, 2400],
    "C=O": [1650, 1750],
    "C=C": [1500, 1650],
    "C-O": [1250, 1450],
    "C-O-C": [950, 1250],
}


class TestSuperposition(unittest.TestCase):
    def test_active_functional_groups(self):
        partial_groups = {
            name: bounds for name, bounds in DEFAULT_GROUPS.items() if name != "C-H"
        }
        custom_groups = {"Custom": [700, 850], "C=O": DEFAULT_GROUPS["C=O"]}
        cases = [
            (mode, name, groups)
            for mode in ("box", "full-lines", "lines")
            for name, groups in (
                ("one-removed", partial_groups),
                ("custom", custom_groups),
                ("all-removed", {}),
            )
        ]
        cases.extend([("lines", "all", DEFAULT_GROUPS), ("none", "all-removed", {})])

        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            spectrum = root / "synthetic.txt"
            centers = (775, 1100, 1350, 1575, 1700, 2350, 2900, 3400)
            lines = []
            for wavenumber in range(400, 4001, 5):
                transmittance = 90 - sum(
                    6 * math.exp(-((wavenumber - center) / 25) ** 2)
                    for center in centers
                )
                lines.append(f"{wavenumber} {transmittance:.6f}")
            spectrum.write_text("\n".join(lines), encoding="utf-8")
            env = os.environ.copy()
            env["MPLCONFIGDIR"] = str(root / "matplotlib")
            for mode, name, groups in cases:
                with self.subTest(mode=mode, groups=name):
                    output = root / f"{mode}-{name}"
                    config = root / "groups.json"
                    config.write_text(json.dumps(groups), encoding="utf-8")
                    result = subprocess.run(
                        [
                            sys.executable, str(SCRIPT),
                            "--files", str(spectrum), "--labels", "synthetic", "--indices", "0",
                            "--superimpose-files", str(spectrum), "--superimpose-labels", "synthetic",
                            "--groups", str(config), "--mode", mode,
                            "--out-dir", str(output),
                        ],
                        cwd=root,
                        env=env,
                        capture_output=True,
                        text=True,
                        timeout=60,
                    )
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    for filename in (
                        "transmittance_0.png", "absorbance_0.png", "superposition_0.png",
                        "super_transmittance.png", "super_absorbance.png", "super_superposition.png",
                    ):
                        path = output / filename
                        self.assertTrue(path.is_file(), f"{filename} missing:\n{result.stdout}")
                        with Image.open(path) as image:
                            self.assertEqual(image.format, "PNG")
                            self.assertGreater(image.width, 100)
                            self.assertGreater(image.height, 100)
                            image.verify()
                    self.assertTrue((output / "reporte_picos_valleys_0.csv").is_file())
                    self.assertNotIn("Error plotting superposition", result.stdout)


if __name__ == "__main__":
    unittest.main()

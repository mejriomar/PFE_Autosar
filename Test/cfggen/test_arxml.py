"""ARXML round trip: YAML -> ARXML -> generated C must equal YAML -> generated C."""
import re
import subprocess
import sys
import tempfile
import os
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
CFGGEN = ROOT / "Tools" / "cfggen" / "cfggen.py"
sys.path.insert(0, str(ROOT / "Tools" / "cfggen"))
import arxml  # noqa: E402
import cfggen  # noqa: E402

CONFIGS = sorted(ROOT.glob("examples/*/config.yaml")) + sorted(ROOT.glob("Config/yaml/config_*.yaml")) \
    + [ROOT / "Test" / "config" / "config_test.yaml"]
HEADER = re.compile(r"^.*(source|Source|sha|hash).*$", re.M)   # file name / hash lines differ


def run(*args):
    return subprocess.run([sys.executable, str(CFGGEN), *map(str, args)], capture_output=True, text=True)


def normalised(yml, dest):
    """offset/cycle of an alarm that is not auto-started have no ECUC parameter: drop them."""
    cfg = cfggen.load_yaml(yml)
    for a in cfg["os"].get("alarms", []):
        if not a.get("autostart"):
            a.pop("offset", None)
            a.pop("cycle", None)
    dest.write_text(yaml.safe_dump(cfg, sort_keys=False), encoding="utf-8")
    return dest


def tree(d):
    return {p.name: HEADER.sub("", p.read_text()) for p in sorted(Path(d).glob("*"))}


class ArxmlRoundTrip(unittest.TestCase):
    def test_every_configuration_round_trips(self):
        for src in CONFIGS:
            with self.subTest(config=str(src.relative_to(ROOT))):
                with tempfile.TemporaryDirectory() as t:
                    t = Path(t)
                    x = t / "c.arxml"
                    yml = normalised(src, t / "ref.yaml")
                    r = run("--config", yml, "--export-arxml", x)
                    self.assertEqual(r.returncode, 0, r.stderr)
                    a = run("--config", yml, "--out", t / "a")
                    b = run("--config", x, "--out", t / "b")
                    self.assertEqual(a.returncode, 0, a.stderr)
                    self.assertEqual(b.returncode, 0, b.stderr)
                    self.assertEqual(tree(t / "a"), tree(t / "b"))

    def test_dictionary_is_equivalent_after_round_trip(self):
        """Same dictionary except for values that the writer makes explicit."""
        cfg = cfggen.load_yaml(ROOT / "examples" / "17_schedule_tables" / "config.yaml")
        with tempfile.TemporaryDirectory() as t:
            x = Path(t) / "c.arxml"
            x.write_text(arxml.to_arxml(cfg), encoding="utf-8")
            back = arxml.from_arxml(x)
        self.assertEqual(back["os"]["tasks"], cfg["os"]["tasks"])
        for st in back["os"]["schedule_tables"]:
            st.pop("repeating")                       # explicit in ARXML (mandatory parameter)
        self.assertEqual(back["os"]["schedule_tables"], cfg["os"]["schedule_tables"])
        self.assertEqual(back["port"], cfg["port"])

    def test_invalid_arxml_is_reported(self):
        with tempfile.TemporaryDirectory() as t:
            x = Path(t) / "bad.arxml"
            x.write_text("<AUTOSAR xmlns='http://autosar.org/schema/r4.0'/>")
            r = run("--config", x, "--check")
            self.assertEqual(r.returncode, 2)
            self.assertIn("ECUC-MODULE-CONFIGURATION-VALUES", r.stderr)

    def test_semantic_errors_still_detected_from_arxml(self):
        cfg = cfggen.load_yaml(ROOT / "examples" / "06_resources" / "config.yaml")
        text = arxml.to_arxml(cfg).replace("<VALUE>3</VALUE>", "<VALUE>999</VALUE>", 1)
        with tempfile.TemporaryDirectory() as t:
            x = Path(t) / "e.arxml"
            x.write_text(text)
            r = run("--config", x, "--check")
            self.assertEqual(r.returncode, 1)


DEFS = os.environ.get("ECUC_DEFS", "")


@unittest.skipUnless(DEFS and Path(DEFS).is_file(),
                     "set ECUC_DEFS to AUTOSAR_CP_MOD_ECUConfigurationParameters.arxml")
class OfficialDefinitions(unittest.TestCase):
    def test_exported_files_match_the_official_ecuc_definitions(self):
        import ecuc_validate
        for src in CONFIGS:
            with self.subTest(config=str(src.relative_to(ROOT))):
                with tempfile.TemporaryDirectory() as t:
                    x = Path(t) / "c.arxml"
                    run("--config", src, "--export-arxml", x)
                    self.assertEqual(ecuc_validate.validate(x, DEFS), [])

    def test_validator_reports_a_wrong_value(self):
        import ecuc_validate
        cfg = cfggen.load_yaml(ROOT / "examples" / "01_tasks" / "config.yaml")
        text = arxml.to_arxml(cfg).replace("<VALUE>EXTENDED</VALUE>", "<VALUE>MAYBE</VALUE>")
        with tempfile.TemporaryDirectory() as t:
            x = Path(t) / "c.arxml"
            x.write_text(text)
            self.assertTrue(any("OsStatus" in f for f in ecuc_validate.validate(x, DEFS)))


if __name__ == "__main__":
    unittest.main()

"""Tests of the configuration generator (Sujet 1, v0)."""
import copy
import hashlib
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
CFGGEN = ROOT / "Tools" / "cfggen" / "cfggen.py"
DEFAULT = ROOT / "Config" / "yaml" / "config_default.yaml"
ALT = ROOT / "Config" / "yaml" / "config_alt.yaml"
INVALID = ROOT / "Config" / "yaml" / "invalid"


def run(config, out=None, check=False):
    cmd = [sys.executable, str(CFGGEN), "--config", str(config)]
    if out is not None:
        cmd += ["--out", str(out)]
    if check:
        cmd.append("--check")
    return subprocess.run(cmd, capture_output=True, text=True)


def tree_hash(directory):
    h = hashlib.sha256()
    for p in sorted(Path(directory).rglob("*")):
        if p.is_file():
            h.update(p.name.encode())
            h.update(p.read_bytes())
    return h.hexdigest()


class GeneratorTests(unittest.TestCase):
    def mutate(self, tmp, fn):
        cfg = yaml.safe_load(DEFAULT.read_text(encoding="utf-8"))
        cfg = copy.deepcopy(cfg)
        fn(cfg)
        path = Path(tmp) / "mutated.yaml"
        path.write_text(yaml.safe_dump(cfg), encoding="utf-8")
        return path

    def test_default_configuration_generates_expected_values(self):
        with tempfile.TemporaryDirectory() as tmp:
            r = run(DEFAULT, tmp)
            self.assertEqual(r.returncode, 0, r.stderr)
            files = {p.name for p in Path(tmp).iterdir()}
            self.assertEqual(len(files), 9)
            mcu = (Path(tmp) / "Mcu_PBcfg.c").read_text()
            self.assertIn("LL_RCC_PSIFREQ_144MHZ", mcu)
            self.assertIn("LL_RCC_PSIREF_24MHZ", mcu)
            self.assertIn("LL_FLASH_LATENCY_4WS", mcu)
            self.assertIn("LL_FLASH_PROGRAM_DELAY_2", mcu)
            self.assertIn("LL_AHB2_GRP1_PERIPH_GPIOA", (Path(tmp) / "Port_PBcfg.c").read_text())
            self.assertIn("PORT_PIN_LED_GREEN", (Path(tmp) / "Port_Cfg.h").read_text())
            self.assertIn("DIO_LED_GREEN", (Path(tmp) / "Dio_Cfg.h").read_text())
            self.assertIn("(144000000UL)", (Path(tmp) / "Os_Cfg.h").read_text())

    def test_configuration_without_alarms_is_valid(self):
        import yaml, json
        with tempfile.TemporaryDirectory() as tmp:
            cfg = yaml.safe_load(Path(DEFAULT).read_text())
            del cfg["os"]["alarms"]
            src = Path(tmp) / "no_alarm.yaml"
            src.write_text(yaml.safe_dump(cfg))
            out = Path(tmp) / "gen"
            r = run(str(src), str(out))
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("OS_ALARM_COUNT       (0U)", (out / "Os_Cfg.h").read_text())

    def test_second_configuration_changes_pin_clock_and_priorities(self):
        with tempfile.TemporaryDirectory() as tmp:
            r = run(ALT, tmp)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("LL_RCC_PSIFREQ_100MHZ", (Path(tmp) / "Mcu_PBcfg.c").read_text())
            self.assertIn("LL_FLASH_PROGRAM_DELAY_1", (Path(tmp) / "Mcu_PBcfg.c").read_text())
            port = (Path(tmp) / "Port_PBcfg.c").read_text()
            self.assertIn("GPIOB, 0U", port)
            self.assertIn("PORT_OTYPE_OPENDRAIN", port)
            lcfg = (Path(tmp) / "Os_Lcfg.c").read_text()
            self.assertIn("{ OsTask_Init, 5U, 1U,", lcfg)
            self.assertIn("{ OsTask_Bsw10ms, 1U, 1U,", lcfg)
            self.assertIn("{ OsTask_App100ms, 4U, 1U,", lcfg)

    def test_driver_code_is_never_modified(self):
        sources = ROOT / "Mcal"
        before = tree_hash(sources)
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(run(DEFAULT, tmp).returncode, 0)
            self.assertEqual(run(ALT, tmp).returncode, 0)
        self.assertEqual(before, tree_hash(sources))

    def test_generation_is_deterministic(self):
        with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
            run(DEFAULT, a)
            run(DEFAULT, b)
            self.assertEqual(tree_hash(a), tree_hash(b))

    def test_invalid_examples_are_rejected_with_explicit_codes(self):
        expected = {
            "pin_conflict.yaml": ["PIN_CONFLICT"],
            "clock_too_fast.yaml": ["CLOCK_LIMIT"],
            "af_unavailable.yaml": ["AF_UNAVAILABLE"],
            "dio_on_alternate_pin.yaml": ["DIO_PIN_MODE", "ALARM_TASK_UNKNOWN"],
        }
        for name, codes in expected.items():
            with self.subTest(name), tempfile.TemporaryDirectory() as tmp:
                out = Path(tmp) / "gen"
                r = run(INVALID / name, out)
                self.assertEqual(r.returncode, 1, r.stderr)
                for code in codes:
                    self.assertIn(f"ERROR[{code}]", r.stderr)
                self.assertFalse(out.exists(), "nothing must be generated on error")

    def test_semantic_errors(self):
        cases = {
            "PIN_UNKNOWN": lambda c: c["port"]["pins"][0].update(pin="PE2"),
            "PIN_UNKNOWN ": lambda c: c["port"]["pins"][0].update(pin="PA16"),
            "DUPLICATE_NAME": lambda c: c["os"]["tasks"].append(dict(c["os"]["tasks"][0], entry="Other")),
            "OS_NO_INIT_TASK": lambda c: c["os"]["tasks"][0].update(name="OS_TASK_FIRST"),
            "DIO_PIN_UNKNOWN": lambda c: c["dio"]["channels"][0].update(pin="NO_SUCH_PIN"),
            "DIO_DUPLICATE_PIN": lambda c: c["dio"]["channels"].append({"name": "DIO_OTHER", "pin": "LED_GREEN"}),
            "AF_IGNORED": lambda c: c["port"]["pins"][0].update(af=1),
            "CLOCK_PSI": lambda c: c["mcu"]["clock"].update(sysclk_hz=120000000),
            "TARGET": lambda c: c.update(target="stm32f407vg"),
            "OS_APPMODE_UNKNOWN": lambda c: c["os"]["tasks"][1].update(app_modes=["NO_SUCH_MODE"]),
            "OS_ALARM_COUNTER_UNKNOWN": lambda c: c["os"]["alarms"][0].update(counter="NO_SUCH_COUNTER"),
            "OS_RES_TASK_UNKNOWN": lambda c: c["os"].update(resources=[{"name": "RES_X", "tasks": ["NO_SUCH_TASK"]}]),
            "OS_EVENT_UNKNOWN": lambda c: c["os"]["tasks"][1].update(events=["EV_NOT_DECLARED"]),
            "SCHEMA": lambda c: c["os"].update(unknown_key=1),
            "OS_RES_TASK_UNKNOWN ": lambda c: c["os"].update(
                internal_resources=[{"name": "GRP", "tasks": ["NO_SUCH_TASK"]}]),
            "OS_INTRES_TWICE": lambda c: c["os"].update(internal_resources=[
                {"name": "GRP_A", "tasks": ["OS_TASK_INIT"]},
                {"name": "GRP_B", "tasks": ["OS_TASK_INIT"]}]),
            "OS_ISR1_VECTOR": lambda c: c["os"].update(isrs=[
                {"name": "My_Isr", "category": 1, "irq": "EXTI0_IRQn", "vector": "EXTI0_IRQHandler"}]),
            "OS_ISR2_VECTOR": lambda c: c["os"].update(isrs=[
                {"name": "My_Isr", "category": 2, "irq": "EXTI0_IRQn", "priority": 3}]),
            "OS_ISR2_PRIORITY": lambda c: c["os"].update(isrs=[
                {"name": "My_Isr", "category": 2, "irq": "EXTI0_IRQn", "vector": "EXTI0_IRQHandler"}]),
            "OS_ISR_VECTOR_TWICE": lambda c: c["os"].update(isrs=[
                {"name": "Isr_A", "category": 2, "irq": "EXTI0_IRQn", "vector": "EXTI0_IRQHandler", "priority": 2},
                {"name": "Isr_B", "category": 2, "irq": "EXTI0_IRQn", "vector": "EXTI0_IRQHandler", "priority": 3}]),
            "OS_RES_ISR_UNKNOWN": lambda c: c["os"].update(
                resources=[{"name": "RES_X", "isrs": ["Nobody"]}]),
            "OS_RES_ISR_CATEGORY": lambda c: c["os"].update(
                isrs=[{"name": "EXTI1_IRQHandler", "category": 1, "irq": "EXTI1_IRQn"}],
                resources=[{"name": "RES_X", "isrs": ["EXTI1_IRQHandler"]}]),
            "OS_ALARM_TARGET_UNKNOWN": lambda c: c["os"]["alarms"][0].update(action="increment_counter", target_counter="NO_SUCH"),
            "OS_ALARM_TARGET_HARDWARE": lambda c: c["os"]["alarms"][0].update(action="increment_counter", target_counter="OS_COUNTER_SYSTEM"),
            "OS_ST_INITIAL_OFFSET": lambda c: c["os"].update(counters=[{"name": "CNT_X", "max_allowed_value": 100, "min_cycle": 5}], schedule_tables=[{"name": "ST_X", "counter": "CNT_X", "duration": 50, "expiry_points": [{"offset": 2, "actions": [{"task": "OS_TASK_INIT"}]}]}]),
            "OS_ST_DELAY": lambda c: c["os"].update(counters=[{"name": "CNT_X", "max_allowed_value": 100, "min_cycle": 5}], schedule_tables=[{"name": "ST_X", "counter": "CNT_X", "duration": 50, "expiry_points": [{"offset": 5, "actions": [{"task": "OS_TASK_INIT"}]}, {"offset": 8, "actions": [{"task": "OS_TASK_INIT"}]}]}]),
            "SCHEMA  ": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 5, "expiry_points": [{"offset": 1, "actions": []}]}]),
            "OS_RES_NO_USER": lambda c: c["os"].update(resources=[{"name": "RES_X"}]),
            "OS_ST_OFFSETS": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 10, "expiry_points": [{"offset": 5, "actions": [{"task": "OS_TASK_INIT"}]}, {"offset": 3, "actions": [{"task": "OS_TASK_INIT"}]}]}]),
            "OS_ST_FINAL_DELAY": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 5, "repeating": True, "expiry_points": [{"offset": 5, "actions": [{"task": "OS_TASK_INIT"}]}]}]),
            "OS_ST_COUNTER_UNKNOWN": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 5, "expiry_points": [{"offset": 1, "actions": [{"task": "OS_TASK_INIT"}]}], "counter": "NO_SUCH"}]),
            "ALARM_TASK_UNKNOWN": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 5, "expiry_points": [{"offset": 1, "actions": [{"task": "NO_SUCH_TASK"}]}]}]),
            "OS_EVENT_UNKNOWN ": lambda c: c["os"].update(schedule_tables=[{"name": "ST_X", "duration": 5, "expiry_points": [{"offset": 1, "actions": [{"task": "OS_TASK_INIT", "event": "EV_NO"}]}]}]),
        }
        for code, fn in cases.items():
            code = code.strip()
            with self.subTest(code), tempfile.TemporaryDirectory() as tmp:
                path = self.mutate(tmp, fn)
                r = run(path, check=True)
                self.assertEqual(r.returncode, 1, r.stderr)
                self.assertIn(f"ERROR[{code}]", r.stderr)

    def test_isr_and_internal_resource_generation(self):
        def add(c):
            tasks = c["os"]["tasks"]
            c["os"]["internal_resources"] = [{"name": "GRP", "tasks": [tasks[0]["name"], tasks[1]["name"]]}]
            c["os"]["isrs"] = [
                {"name": "Isr_Cat2", "category": 2, "irq": "EXTI0_IRQn",
                 "vector": "EXTI0_IRQHandler", "priority": 4},
                {"name": "EXTI1_IRQHandler", "category": 1, "irq": "EXTI1_IRQn"}]
        with tempfile.TemporaryDirectory() as tmp:
            path = self.mutate(tmp, add)
            out = Path(tmp) / "gen"
            r = run(path, out=out)
            self.assertEqual(r.returncode, 0, r.stderr)
            lcfg = (out / "Os_Lcfg.c").read_text(encoding="utf-8")
            cfg = (out / "Os_Cfg.h").read_text(encoding="utf-8")
            self.assertIn("void EXTI0_IRQHandler(void)", lcfg)       # category 2 wrapper
            self.assertIn("Os_Isr2_Exit(previous);", lcfg)
            self.assertNotIn("void EXTI1_IRQHandler(void)", lcfg)    # category 1: user vector
            self.assertIn("OS_TASKFLAG_INTRES", lcfg)
            self.assertIn("#define OS_ISR_COUNT         (2U)", cfg)
            self.assertIn("#define OSTICKDURATION", cfg)

    def test_unverified_af_is_a_warning_not_an_error(self):
        def fn(c):
            c["port"]["pins"].append({"name": "SPI_MISO", "pin": "PB4", "mode": "alternate", "af": 5})
        with tempfile.TemporaryDirectory() as tmp:
            r = run(self.mutate(tmp, fn), check=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("WARNING[AF_UNVERIFIED]", r.stderr)

    def test_missing_file_is_an_io_error(self):
        r = run(ROOT / "does_not_exist.yaml", check=True)
        self.assertEqual(r.returncode, 2)
        self.assertIn("ERROR[IO]", r.stderr)


if __name__ == "__main__":
    unittest.main()

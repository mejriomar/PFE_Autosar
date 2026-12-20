#!/usr/bin/env python3
"""cfggen - configuration validator and C code generator (Sujet 1, v0).

Reads a YAML configuration, validates it against a JSON schema and against the
device description (pins, alternate functions, clock limits, OS rules), then
renders the C/H configuration files used by the drivers. Driver code is never
modified: only generated files change.

Exit codes: 0 = OK, 1 = invalid configuration, 2 = usage / I/O error.
"""
import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

import jsonschema
import yaml

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arxml  # noqa: E402  (same directory)
from jinja2 import Environment, FileSystemLoader, StrictUndefined

VERSION = "0.1.0"
TOOL_DIR = Path(__file__).resolve().parent
DEFAULT_SCHEMA = TOOL_DIR / "schema" / "config.schema.json"
DEFAULT_DEVICE = TOOL_DIR / "devices" / "stm32c562re.yaml"
TEMPLATE_DIR = TOOL_DIR / "templates"

PIN_RE = re.compile(r"^P([A-Z])([0-9]{1,2})$")

MODE_C = {"input": "PORT_MODE_INPUT", "output": "PORT_MODE_OUTPUT",
          "alternate": "PORT_MODE_ALTERNATE", "analog": "PORT_MODE_ANALOG"}
OTYPE_C = {"push_pull": "PORT_OTYPE_PUSHPULL", "open_drain": "PORT_OTYPE_OPENDRAIN"}
SPEED_C = {"low": "PORT_SPEED_LOW", "medium": "PORT_SPEED_MEDIUM",
           "high": "PORT_SPEED_HIGH", "very_high": "PORT_SPEED_VERYHIGH"}
PULL_C = {"none": "PORT_PULL_NONE", "up": "PORT_PULL_UP", "down": "PORT_PULL_DOWN"}

# (template, output file)
OUTPUTS = [
    ("Det_Cfg.h.j2", "Det_Cfg.h"),
    ("Mcu_Cfg.h.j2", "Mcu_Cfg.h"),
    ("Mcu_PBcfg.c.j2", "Mcu_PBcfg.c"),
    ("Port_Cfg.h.j2", "Port_Cfg.h"),
    ("Port_PBcfg.c.j2", "Port_PBcfg.c"),
    ("Dio_Cfg.h.j2", "Dio_Cfg.h"),
    ("Dio_PBcfg.c.j2", "Dio_PBcfg.c"),
    ("Os_Cfg.h.j2", "Os_Cfg.h"),
    ("Os_Lcfg.c.j2", "Os_Lcfg.c"),
]


class Report:
    """Collects errors and warnings with a stable code."""

    def __init__(self):
        self.errors = []
        self.warnings = []

    def error(self, code, message):
        self.errors.append((code, message))

    def warn(self, code, message):
        self.warnings.append((code, message))

    def print(self, stream=sys.stderr):
        for code, msg in self.warnings:
            print(f"WARNING[{code}] {msg}", file=stream)
        for code, msg in self.errors:
            print(f"ERROR[{code}] {msg}", file=stream)


def load_config(path):
    """YAML or ARXML (ECUC values) -> configuration dictionary."""
    if str(path).lower().endswith(".arxml"):
        try:
            return arxml.from_arxml(path)
        except arxml.ArxmlError as exc:
            raise ValueError(f"{path}: {exc}") from None
    return load_yaml(path)


def load_yaml(path):
    with open(path, "r", encoding="utf-8") as f:
        return yaml.safe_load(f)


def check_schema(cfg, schema, rep):
    validator = jsonschema.Draft7Validator(schema)
    for err in sorted(validator.iter_errors(cfg), key=lambda e: list(e.absolute_path)):
        where = "/".join(str(p) for p in err.absolute_path) or "(root)"
        rep.error("SCHEMA", f"{where}: {err.message}")


def parse_pin(text):
    m = PIN_RE.match(text)
    if not m:
        return None
    return m.group(1), int(m.group(2))


def build_mcu(cfg, dev, rep):
    """HSE -> PSI -> SYSCLK model of the STM32C5 (see devices/stm32c562re.yaml)."""
    clkcfg = cfg["mcu"]["clock"]
    sysclk = clkcfg["sysclk_hz"]
    clk = dev["clock"]
    if sysclk > clk["sysclk_max_hz"]:
        rep.error("CLOCK_LIMIT",
                  f"mcu.clock.sysclk_hz={sysclk} exceeds the device maximum "
                  f"{clk['sysclk_max_hz']} Hz")
        return None
    if sysclk not in clk["psi_out"]:
        rep.error("CLOCK_PSI",
                  f"mcu.clock.sysclk_hz={sysclk} is not a supported PSI output "
                  f"({', '.join(str(k) for k in sorted(clk['psi_out']))} Hz)")
        return None
    hse = clkcfg.get("hse_hz", clk["hse_hz"])
    if hse not in clk["psi_ref"]:
        rep.error("CLOCK_PSI",
                  f"mcu.clock.hse_hz={hse} is not a supported PSI reference "
                  f"({', '.join(str(k) for k in sorted(clk['psi_ref']))} Hz)")
        return None
    lat = None
    for entry in clk["flash_latency"]:
        if sysclk <= entry["max_hz"]:
            lat = entry
            break
    delay = None
    for entry in clk["flash_prog_delay"]:
        if sysclk <= entry["max_hz"]:
            delay = entry
            break
    if lat is None or delay is None:
        rep.error("CLOCK_LIMIT", "no flash latency entry covers the requested SYSCLK")
        return None
    return {"sysclk_hz": sysclk, "hse_hz": hse,
            "psi_freq": clk["psi_out"][sysclk], "psi_ref": clk["psi_ref"][hse],
            "psi_source": "LL_RCC_PSISOURCE_HSE",
            "flash_ws": lat["ws"], "flash_latency": lat["ll"], "prog_delay": delay["ll"]}


def build_port(cfg, dev, rep):
    pins_out = []
    names = {}
    physical = {}
    ports_used = []
    periphs = []
    for p in cfg["port"]["pins"]:
        name = p["name"]
        if name in names:
            rep.error("DUPLICATE_NAME", f"port pin name '{name}' is defined twice")
            continue
        names[name] = p
        parsed = parse_pin(p["pin"])
        if parsed is None:
            rep.error("PIN_UNKNOWN", f"'{name}': invalid pin '{p['pin']}'")
            continue
        letter, num = parsed
        port = dev["ports"].get(letter)
        if port is None or num not in port["pins"]:
            rep.error("PIN_UNKNOWN",
                      f"'{name}': pin {p['pin']} does not exist on {dev['name']}")
            continue
        if p["pin"] in physical:
            rep.error("PIN_CONFLICT",
                      f"pin {p['pin']} is assigned twice: '{physical[p['pin']]}' and '{name}'")
            continue
        physical[p["pin"]] = name

        mode = p["mode"]
        af = p.get("af")
        af_num = 0
        if mode == "alternate":
            if af is None:
                rep.error("AF_MISSING", f"'{name}': mode alternate requires 'af'")
            elif isinstance(af, int):
                if not 0 <= af <= 15:
                    rep.error("AF_RANGE", f"'{name}': af {af} out of range 0..15")
                else:
                    af_num = af
                    rep.warn("AF_UNVERIFIED",
                             f"'{name}': numeric af {af} on {p['pin']} is not checked")
            else:
                table = dev.get("af", {}).get(p["pin"])
                if table is None:
                    rep.error("AF_UNKNOWN",
                              f"'{name}': no alternate-function data for {p['pin']}; "
                              f"use a numeric af or complete the device table")
                elif af not in table:
                    rep.error("AF_UNAVAILABLE",
                              f"'{name}': signal {af} is not available on {p['pin']} "
                              f"(available: {', '.join(sorted(table))})")
                else:
                    af_num = table[af]
        elif af is not None:
            rep.error("AF_IGNORED", f"'{name}': 'af' is only valid with mode alternate")

        init = p.get("init", "low")
        if mode != "output" and "init" in p:
            rep.error("INIT_IGNORED", f"'{name}': 'init' is only valid with mode output")
        if mode != "output" and p.get("direction_changeable", False) and mode != "input":
            rep.error("DIR_CHANGEABLE",
                      f"'{name}': direction_changeable requires mode input or output")

        if letter not in ports_used:
            ports_used.append(letter)
            periphs.append(port["ll_periph"])

        pins_out.append({
            "name": name, "pin": p["pin"], "gpio": port["gpio"], "num": num,
            "mode": mode, "mode_c": MODE_C[mode],
            "otype_c": OTYPE_C[p.get("otype", "push_pull")],
            "speed_c": SPEED_C[p.get("speed", "low")],
            "pull_c": PULL_C[p.get("pull", "none")],
            "af": af_num,
            "init_c": "STD_HIGH" if init == "high" else "STD_LOW",
            "dir_changeable_c": "TRUE" if p.get("direction_changeable", False) else "FALSE",
        })
    return {"pins": pins_out, "ahb2enr": " | ".join(periphs),
            "ports_used": sorted(ports_used)}, names


def build_dio(cfg, port_model, rep):
    by_name = {p["name"]: p for p in port_model["pins"]}
    channels = []
    seen = {}
    used_pins = {}
    for c in cfg["dio"]["channels"]:
        name = c["name"]
        if name in seen:
            rep.error("DUPLICATE_NAME", f"dio channel '{name}' is defined twice")
            continue
        seen[name] = True
        pin = by_name.get(c["pin"])
        if pin is None:
            rep.error("DIO_PIN_UNKNOWN",
                      f"dio channel '{name}' refers to unknown port pin '{c['pin']}'")
            continue
        if pin["mode"] not in ("input", "output"):
            rep.error("DIO_PIN_MODE",
                      f"dio channel '{name}': pin '{c['pin']}' has mode {pin['mode']} "
                      f"(Dio needs input or output)")
            continue
        if c["pin"] in used_pins:
            rep.error("DIO_DUPLICATE_PIN",
                      f"pin '{c['pin']}' is used by dio channels '{used_pins[c['pin']]}' and '{name}'")
            continue
        used_pins[c["pin"]] = name
        channels.append({"name": name, "pin_name": c["pin"], "pin": pin["pin"],
                         "gpio": pin["gpio"], "num": pin["num"]})
    return {"channels": channels}


def build_os(cfg, mcu_model, rep):
    os_cfg = cfg["os"]
    tick_hz = os_cfg["tick_hz"]
    cpu_hz = mcu_model["sysclk_hz"] if mcu_model else 0
    if cpu_hz:
        if cpu_hz % tick_hz:
            rep.warn("OS_TICK_ROUNDING",
                     f"SYSCLK {cpu_hz} is not a multiple of tick_hz {tick_hz}: tick is rounded")
        if cpu_hz // tick_hz - 1 > 0xFFFFFF:
            rep.error("OS_TICK_RANGE",
                      "SysTick reload value exceeds 24 bits: increase tick_hz")

    hooks_in = os_cfg.get("hooks", {})
    hooks = {"startup": hooks_in.get("startup", True),
             "shutdown": hooks_in.get("shutdown", False),
             "error": hooks_in.get("error", False),
             "pre_task": hooks_in.get("pre_task", False),
             "post_task": hooks_in.get("post_task", False)}

    # Application modes: index 0 is always OSDEFAULTAPPMODE
    modes = os_cfg.get("app_modes", ["OSDEFAULTAPPMODE"])
    if modes[0] != "OSDEFAULTAPPMODE":
        rep.error("OS_APPMODE_DEFAULT", "the first application mode must be OSDEFAULTAPPMODE")
    if len(set(modes)) != len(modes):
        rep.error("DUPLICATE_NAME", "application modes must be unique")

    def mode_mask(names, owner):
        mask = 0
        for m in names or ["OSDEFAULTAPPMODE"]:
            if m not in modes:
                rep.error("OS_APPMODE_UNKNOWN", f"{owner}: unknown application mode '{m}'")
            else:
                mask |= 1 << modes.index(m)
        return mask

    # Events: global names, one bit each
    events = []
    event_mask = {}
    for i, e in enumerate(os_cfg.get("events", [])):
        if e in event_mask:
            rep.error("DUPLICATE_NAME", f"event '{e}' is defined twice")
            continue
        event_mask[e] = 1 << i
        events.append({"name": e, "mask": 1 << i})

    # Tasks
    tasks = []
    task_names = {}
    entries = {}
    for t in os_cfg["tasks"]:
        name = t["name"]
        if name in task_names:
            rep.error("DUPLICATE_NAME", f"task '{name}' is defined twice")
            continue
        if t["entry"] in entries:
            rep.error("DUPLICATE_ENTRY",
                      f"entry '{t['entry']}' is used by tasks '{entries[t['entry']]}' and '{name}'")
            continue
        task_names[name] = len(tasks)
        entries[t["entry"]] = name
        ev_names = t.get("events", [])
        for e in ev_names:
            if e not in event_mask:
                rep.error("OS_EVENT_UNKNOWN", f"task '{name}' uses undeclared event '{e}'")
        extended = bool(ev_names)
        max_act = t.get("max_activations", 1)
        if extended and max_act != 1:
            rep.error("OS_EXT_ACTIVATIONS",
                      f"task '{name}' is extended (has events): max_activations must be 1")
        flags = []
        if extended:
            flags.append("OS_TASKFLAG_EXTENDED")
        if t.get("schedule", "full") == "non":
            flags.append("OS_TASKFLAG_NONPREEMPT")
        if t.get("autostart", False):
            flags.append("OS_TASKFLAG_AUTOSTART")
        tasks.append({"name": name, "entry": t["entry"], "priority": t["priority"],
                      "max_activations": max_act, "flags": " | ".join(flags) or "0U",
                      "extended": extended, "events": ev_names,
                      "app_mask": mode_mask(t.get("app_modes"), f"task '{name}'"),
                      "stack_words": t.get("stack_words", 256)})
    if "OS_TASK_INIT" not in task_names:
        rep.error("OS_NO_INIT_TASK",
                  "a task named OS_TASK_INIT is required (activated by StartupHook)")

    # Internal resources (OSEK 8.7): a group of tasks that cannot preempt each other.
    # The ceiling is the highest priority of the group; a task occupies it while it runs.
    int_names = {}
    internal_resources = []
    for r in os_cfg.get("internal_resources", []):
        if r["name"] in int_names:
            rep.error("DUPLICATE_NAME", f"internal resource '{r['name']}' is defined twice")
            continue
        int_names[r["name"]] = True
        prios = []
        for tn in r["tasks"]:
            if tn not in task_names:
                rep.error("OS_RES_TASK_UNKNOWN",
                          f"internal resource '{r['name']}' is assigned to unknown task '{tn}'")
                continue
            tk = tasks[task_names[tn]]
            if tk.get("_int_members"):
                rep.error("OS_INTRES_TWICE",
                          f"task '{tn}' is assigned to more than one internal resource")
                continue
            prios.append(tk["priority"])
            tk.setdefault("_int_members", []).append(r["name"])
        ceil = max(prios or [0])
        internal_resources.append({"name": r["name"], "ceiling": ceil, "tasks": r["tasks"]})
        for tn in r["tasks"]:
            if tn in task_names:
                tasks[task_names[tn]]["int_ceiling"] = ceil
    for tk in tasks:
        if not tk.get("_int_members"):
            tk["int_ceiling"] = 0
        else:
            tk["flags"] = (tk["flags"] + " | " if tk["flags"] != "0U" else "") + "OS_TASKFLAG_INTRES"

    # ISRs: category 1 (no OS call, hardware priority 0) and category 2 (OS aware)
    isrs = []
    isr_names = {}
    vectors = {}
    for i in os_cfg.get("isrs", []):
        name = i["name"]
        if name in isr_names:
            rep.error("DUPLICATE_NAME", f"ISR '{name}' is defined twice")
            continue
        isr_names[name] = True
        if name in entries:
            rep.error("DUPLICATE_ENTRY", f"ISR '{name}' has the same name as a task entry")
            continue
        cat = i["category"]
        vector = i.get("vector", name)
        if cat == 1:
            if vector != name:
                rep.error("OS_ISR1_VECTOR",
                          f"ISR '{name}' (category 1) is the vector itself: 'vector' must be "
                          f"'{name}' or omitted")
                continue
            if "priority" in i:
                rep.error("OS_ISR1_PRIORITY",
                          f"ISR '{name}': a category 1 ISR always uses hardware priority 0")
                continue
            prio = 0
        else:
            if "vector" not in i:
                rep.error("OS_ISR2_VECTOR", f"ISR '{name}' (category 2) needs 'vector'")
                continue
            if "priority" not in i:
                rep.error("OS_ISR2_PRIORITY", f"ISR '{name}' (category 2) needs 'priority' 1..14")
                continue
            prio = i["priority"]
        if vector in vectors:
            rep.error("OS_ISR_VECTOR_TWICE",
                      f"vector '{vector}' is used by ISRs '{vectors[vector]}' and '{name}'")
            continue
        vectors[vector] = name
        isrs.append({"name": name, "category": cat, "irq": i["irq"], "vector": vector,
                     "priority": prio})

    # Resources: RES_SCHEDULER first (ceiling = highest task priority)
    max_prio = max([t["priority"] for t in tasks] or [0])
    resources = [{"name": "RES_SCHEDULER", "ceiling": max_prio, "tasks": [], "isrs": [],
                  "isr_shared": False}]
    res_names = {"RES_SCHEDULER": True}
    for r in os_cfg.get("resources", []):
        if r["name"] in res_names:
            rep.error("DUPLICATE_NAME", f"resource '{r['name']}' is defined twice "
                                        f"(RES_SCHEDULER is predefined)")
            continue
        res_names[r["name"]] = True
        prios = []
        for tn in r.get("tasks", []):
            if tn not in task_names:
                rep.error("OS_RES_TASK_UNKNOWN",
                          f"resource '{r['name']}' is used by unknown task '{tn}'")
            else:
                prios.append(tasks[task_names[tn]]["priority"])
        res_isrs = r.get("isrs", [])
        for iname in res_isrs:
            match = [x for x in isrs if x["name"] == iname]
            if not match:
                rep.error("OS_RES_ISR_UNKNOWN",
                          f"resource '{r['name']}' is used by unknown ISR '{iname}'")
            elif match[0]["category"] != 2:
                rep.error("OS_RES_ISR_CATEGORY",
                          f"resource '{r['name']}': ISR '{iname}' is category 1 and cannot "
                          f"use OS resources")
        if not r.get("tasks") and not res_isrs:
            rep.error("OS_RES_NO_USER", f"resource '{r['name']}' has no task and no ISR")
        resources.append({"name": r["name"], "ceiling": max(prios or [0]), "tasks": r.get("tasks", []),
                          "isrs": res_isrs, "isr_shared": bool(res_isrs)})

    # Counters: OS_COUNTER_SYSTEM is the SysTick-driven hardware counter
    counters = [{"name": "OS_COUNTER_SYSTEM", "max": 0xFFFFFFFF, "ticks_per_base": 1,
                 "min_cycle": 1, "hardware": True}]
    counter_idx = {"OS_COUNTER_SYSTEM": 0}
    for c in os_cfg.get("counters", []):
        if c["name"] in counter_idx:
            rep.error("DUPLICATE_NAME", f"counter '{c['name']}' is defined twice "
                                        f"(OS_COUNTER_SYSTEM is predefined)")
            continue
        mc = c.get("min_cycle", 1)
        if mc > c["max_allowed_value"]:
            rep.error("OS_COUNTER_RANGE",
                      f"counter '{c['name']}': min_cycle exceeds max_allowed_value")
        counter_idx[c["name"]] = len(counters)
        counters.append({"name": c["name"], "max": c["max_allowed_value"],
                         "ticks_per_base": c.get("ticks_per_base", 1),
                         "min_cycle": mc, "hardware": False})

    # Alarms
    alarms = []
    alarm_names = {}
    callbacks = []
    for a in os_cfg.get("alarms", []):
        name = a["name"]
        if name in alarm_names:
            rep.error("DUPLICATE_NAME", f"alarm '{name}' is defined twice")
            continue
        alarm_names[name] = True
        action = a.get("action", "activate_task")
        cname = a.get("counter", "OS_COUNTER_SYSTEM")
        if cname not in counter_idx:
            rep.error("OS_ALARM_COUNTER_UNKNOWN", f"alarm '{name}' uses unknown counter '{cname}'")
            continue
        ctr = counters[counter_idx[cname]]
        task = a.get("task")
        ev_mask = 0
        cb = "NULL_PTR"
        if action in ("activate_task", "set_event"):
            if task not in task_names:
                rep.error("ALARM_TASK_UNKNOWN",
                          f"alarm '{name}' targets unknown task '{task}'")
                continue
        if action == "set_event":
            ev = a.get("event")
            tk = tasks[task_names[task]]
            if ev not in event_mask:
                rep.error("OS_EVENT_UNKNOWN", f"alarm '{name}' sets undeclared event '{ev}'")
                continue
            if not tk["extended"] or ev not in tk["events"]:
                rep.error("OS_ALARM_EVENT",
                          f"alarm '{name}': task '{task}' does not own event '{ev}'")
                continue
            ev_mask = event_mask[ev]
        if action == "callback":
            cb = a.get("callback")
            if not cb:
                rep.error("OS_ALARM_CALLBACK", f"alarm '{name}': action callback needs 'callback'")
                continue
            if cb not in callbacks:
                callbacks.append(cb)
        target_idx = 0
        if action == "increment_counter":
            tname = a.get("target_counter")
            if tname not in counter_idx:
                rep.error("OS_ALARM_TARGET_UNKNOWN",
                          f"alarm '{name}': increment_counter needs a known 'target_counter'")
                continue
            if counters[counter_idx[tname]]["hardware"] or counter_idx[tname] == 0:
                rep.error("OS_ALARM_TARGET_HARDWARE",
                          f"alarm '{name}': counter '{tname}' is driven by hardware, "
                          f"only software counters can be incremented")
                continue
            target_idx = counter_idx[tname]
        if action != "increment_counter" and a.get("target_counter"):
            rep.error("OS_ALARM_TARGET", f"alarm '{name}': 'target_counter' only applies to increment_counter")
        if action != "set_event" and a.get("event"):
            rep.error("OS_ALARM_EVENT", f"alarm '{name}': 'event' only applies to set_event")
        autostart = a.get("autostart", False)
        kind = a.get("autostart_type", "relative")
        if autostart:
            if kind == "relative" and a.get("offset", 0) < 1:
                rep.error("OS_ALARM_OFFSET", f"alarm '{name}': relative offset must be >= 1")
            if a.get("offset", 0) > ctr["max"]:
                rep.error("OS_ALARM_RANGE",
                          f"alarm '{name}': offset exceeds counter maximum {ctr['max']}")
            if a.get("cycle", 0) and not (ctr["min_cycle"] <= a.get("cycle", 0) <= ctr["max"]):
                rep.error("OS_ALARM_RANGE",
                          f"alarm '{name}': cycle outside [{ctr['min_cycle']}, {ctr['max']}]")
        alarms.append({"name": name, "action": action, "task": task or "INVALID_TASK",
                       "event_mask": ev_mask, "target": target_idx, "callback": cb, "offset": a.get("offset", 0),
                       "cycle": a.get("cycle", 0), "counter_idx": counter_idx[cname],
                       "autostart": ("OS_AUTOSTART_RELATIVE" if kind == "relative"
                                     else "OS_AUTOSTART_ABSOLUTE") if autostart
                                     else "OS_AUTOSTART_NONE",
                       "app_mask": mode_mask(a.get("app_modes"), f"alarm '{name}'")})
    # an alarm that increments a counter must not close a loop (A -> B -> A would never end)
    edges = {}
    for al in alarms:
        if al["action"] == "increment_counter":
            edges.setdefault(al["counter_idx"], set()).add(al["target"])
    def _reaches(src, dst, seen):
        if src == dst:
            return True
        seen.add(src)
        return any(_reaches(n, dst, seen) for n in edges.get(src, ()) if n not in seen)
    for src, dsts in edges.items():
        if any(_reaches(d, src, set()) for d in dsts):
            rep.error("OS_ALARM_INCREMENT_LOOP",
                      f"counter '{counters[src]['name']}': alarms increment counters in a loop")
            break
    # Schedule tables (AUTOSAR OS): expiry points processed from a counter
    tables = []
    eps = []
    actions = []
    table_names = {}
    for st in os_cfg.get("schedule_tables", []):
        name = st["name"]
        if name in table_names:
            rep.error("DUPLICATE_NAME", f"schedule table '{name}' is defined twice")
            continue
        table_names[name] = True
        cname = st.get("counter", "OS_COUNTER_SYSTEM")
        if cname not in counter_idx:
            rep.error("OS_ST_COUNTER_UNKNOWN", f"schedule table '{name}' uses unknown counter '{cname}'")
            continue
        ctr = counters[counter_idx[cname]]
        dur = st["duration"]
        if dur > ctr["max"]:
            rep.error("OS_ST_DURATION", f"schedule table '{name}': duration {dur} exceeds the "
                                        f"counter maximum {ctr['max']}")
            continue
        points = st["expiry_points"]
        offsets = [p["offset"] for p in points]
        if offsets != sorted(set(offsets)):
            rep.error("OS_ST_OFFSETS", f"schedule table '{name}': expiry point offsets must be "
                                       f"strictly increasing")
            continue
        mn = ctr["min_cycle"]
        repeating = bool(st.get("repeating", False))
        final_delay = dur - offsets[-1]
        if final_delay < 0 or (repeating and final_delay < mn):
            # SWS_Os_00427: single-shot final delay 0..max; SWS_Os_00444: repeating minCycle..max
            rep.error("OS_ST_FINAL_DELAY",
                      f"schedule table '{name}': final delay {final_delay} (duration {dur} - last offset "
                      f"{offsets[-1]}) must be {'>= ' + str(mn) if repeating else '>= 0'}")
            continue
        if offsets[0] != 0 and offsets[0] < mn:
            rep.error("OS_ST_INITIAL_OFFSET",
                      f"schedule table '{name}': initial offset must be 0 or >= min_cycle {mn} (SWS_Os_00443)")
            continue
        if any(b - a < mn for a, b in zip(offsets, offsets[1:])):
            rep.error("OS_ST_DELAY",
                      f"schedule table '{name}': the delay between adjacent expiry points must be "
                      f">= min_cycle {mn} (SWS_Os_00408)")
            continue
        if any(not pt["actions"] for pt in points):
            rep.error("OS_ST_EMPTY_EP",
                      f"schedule table '{name}': every expiry point needs at least one action (SWS_Os_00407)")
            continue
        ok = True
        first_ep = len(eps)
        for pt in points:
            first_act = len(actions)
            # SWS_Os_00412: activations are processed before the events of the same expiry point
            for ac in sorted(pt["actions"], key=lambda x: x.get("event") is not None):
                tn = ac["task"]
                if tn not in task_names:
                    rep.error("ALARM_TASK_UNKNOWN",
                              f"schedule table '{name}' targets unknown task '{tn}'")
                    ok = False
                    continue
                ev = ac.get("event")
                mask = 0
                if ev is not None:
                    tk = tasks[task_names[tn]]
                    if ev not in event_mask:
                        rep.error("OS_EVENT_UNKNOWN",
                                  f"schedule table '{name}' sets undeclared event '{ev}'")
                        ok = False
                        continue
                    if not tk["extended"] or ev not in tk["events"]:
                        rep.error("OS_ALARM_EVENT",
                                  f"schedule table '{name}': task '{tn}' does not own event '{ev}'")
                        ok = False
                        continue
                    mask = event_mask[ev]
                actions.append({"task": tn, "event_mask": mask})
            eps.append({"offset": pt["offset"], "act_first": first_act,
                        "act_count": len(actions) - first_act})
        auto = st.get("autostart")
        auto_kind, auto_start, auto_mask = "OS_AUTOSTART_NONE", 0, 0
        if auto:
            auto_kind = ("OS_AUTOSTART_RELATIVE" if auto["type"] == "relative"
                         else "OS_AUTOSTART_ABSOLUTE")
            auto_start = auto["start"]
            auto_mask = mode_mask(auto.get("app_modes"), f"schedule table '{name}'")
            if auto["type"] == "relative" and auto_start < 1:
                rep.error("OS_ST_START", f"schedule table '{name}': relative start must be >= 1")
            if auto_start + offsets[0] > ctr["max"]:
                rep.error("OS_ST_START", f"schedule table '{name}': start + first offset exceeds "
                                         f"the counter maximum")
        if not ok:
            continue
        tables.append({"name": name, "counter_idx": counter_idx[cname], "duration": dur,
                       "repeating": repeating,
                       "ep_first": first_ep, "ep_count": len(points),
                       "autostart": auto_kind, "autostart_start": auto_start,
                       "app_mask": auto_mask})
    return {"cpu_hz": cpu_hz, "tick_hz": tick_hz, "tasks": tasks, "alarms": alarms,
            "schedule_tables": tables, "expiry_points": eps, "ep_actions": actions,
            "hooks": hooks, "modes": modes, "events": events, "counters": counters,
            "resources": resources, "internal_resources": internal_resources, "isrs": isrs,
            "callbacks": callbacks, "sys_counter": counters[0],
            "stack_check": os_cfg.get("stack_check", True)}


def build_model(cfg, dev, rep):
    if cfg["target"] != dev["name"]:
        rep.error("TARGET", f"config target '{cfg['target']}' does not match device "
                            f"description '{dev['name']}'")
    det_cfg = cfg.get("det", {})
    det = {"dev_error_detect": det_cfg.get("dev_error_detect", True),
           "buffer_size": det_cfg.get("buffer_size", 8)}
    mcu = build_mcu(cfg, dev, rep)
    port, _ = build_port(cfg, dev, rep)
    dio = build_dio(cfg, port, rep)
    os_model = build_os(cfg, mcu, rep)
    return {"det": det, "mcu": mcu, "port": port, "dio": dio, "os": os_model}


def render(model, out_dir, source_path):
    env = Environment(loader=FileSystemLoader(str(TEMPLATE_DIR)), trim_blocks=True,
                      lstrip_blocks=True, keep_trailing_newline=True,
                      undefined=StrictUndefined)
    source_hash = hashlib.sha256(Path(source_path).read_bytes()).hexdigest()[:12]
    ctx = dict(model, version=VERSION, source_name=Path(source_path).name,
               source_hash=source_hash)
    out_dir.mkdir(parents=True, exist_ok=True)
    written = []
    for template, filename in OUTPUTS:
        text = env.get_template(template).render(**ctx)
        text = re.sub(r"\n{3,}", "\n\n", text)       # tidy blank lines
        (out_dir / filename).write_text(text, encoding="utf-8", newline="\n")
        written.append(filename)
    return written


def main(argv=None):
    ap = argparse.ArgumentParser(description="Sujet 1 configuration validator/generator")
    ap.add_argument("--config", required=True, help="configuration file: .yaml or .arxml (ECUC values)")
    ap.add_argument("--export-arxml", metavar="FILE", help="write the configuration as ARXML and exit")
    ap.add_argument("--out", help="output directory for the generated C/H files")
    ap.add_argument("--device", default=str(DEFAULT_DEVICE), help="device description YAML")
    ap.add_argument("--schema", default=str(DEFAULT_SCHEMA), help="JSON schema")
    ap.add_argument("--check", action="store_true", help="validate only, write nothing")
    args = ap.parse_args(argv)

    try:
        cfg = load_config(args.config)
        dev = load_yaml(args.device)
        schema = json.loads(Path(args.schema).read_text(encoding="utf-8"))
    except (OSError, ValueError, yaml.YAMLError, json.JSONDecodeError) as exc:
        print(f"ERROR[IO] {exc}", file=sys.stderr)
        return 2
    if not isinstance(cfg, dict):
        print("ERROR[SCHEMA] (root): configuration must be a mapping", file=sys.stderr)
        return 1

    if args.export_arxml:
        Path(args.export_arxml).write_text(arxml.to_arxml(cfg), encoding="utf-8", newline="\n")
        print(f"cfggen: ARXML written to {args.export_arxml}")
        return 0

    rep = Report()
    check_schema(cfg, schema, rep)
    if rep.errors:
        rep.print()
        return 1

    model = build_model(cfg, dev, rep)
    rep.print()
    if rep.errors:
        print(f"cfggen: {len(rep.errors)} error(s), nothing generated", file=sys.stderr)
        return 1

    if args.check or not args.out:
        print("cfggen: configuration valid")
        return 0

    files = render(model, Path(args.out), args.config)
    print(f"cfggen: configuration valid, {len(files)} files written to {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

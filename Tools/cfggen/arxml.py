"""ARXML (ECUC values) <-> cfggen configuration dictionary.

The reader turns an AUTOSAR ECUC-MODULE-CONFIGURATION-VALUES file into exactly the
dictionary that cfggen loads from YAML, so the schema check, the semantic checks and
the templates are shared and the generated C is identical for the same configuration.
The writer does the opposite (YAML -> ARXML), which is how the 17 examples are migrated.

Definition paths
  All five modules (Os, Mcu, Port, Dio, Det) use the official parameter and container names
  of AUTOSAR_CP_MOD_ECUConfigurationParameters R26-11 under /AUTOSAR/EcucDefs/<Module>, with
  every mandatory parameter written. The STM32 specifics that the official definitions do not
  have (pin mode / speed / pull / alternate function, clock source, task entry function, stack
  size, tick frequency, ISR vector...) are vendor parameters under /Sujet1/EcucDefs/<Module>/...
  The reader uses the vendor parameter when present and falls back on the official one.
  Tools/cfggen/ecuc_validate.py checks a file against the official definitions.

Values are looked up by the last segment of DEFINITION-REF and references by the last
segment of the referenced path, so the package layout of the file is free.
"""
import re
import xml.etree.ElementTree as ET

NS = "http://autosar.org/schema/r4.0"
XSI = "http://www.w3.org/2001/XMLSchema-instance"
OFFICIAL = "/AUTOSAR/EcucDefs"
VENDOR = "/Sujet1/EcucDefs"
VALUES_PKG = "/Sujet1/Ecuc"


class ArxmlError(Exception):
    pass


# --------------------------------------------------------------------------- writer
_DEST = {"float": "ECUC-FLOAT-PARAM-DEF", "int": "ECUC-INTEGER-PARAM-DEF", "bool": "ECUC-BOOLEAN-PARAM-DEF",
         "enum": "ECUC-ENUMERATION-PARAM-DEF", "func": "ECUC-FUNCTION-NAME-DEF",
         "str": "ECUC-STRING-PARAM-DEF"}


def _q(tag):
    return f"{{{NS}}}{tag}"


def _el(parent, tag, text=None, **attrs):
    e = ET.SubElement(parent, _q(tag), attrs)
    if text is not None:
        e.text = str(text)
    return e


class _Container:
    """A container value being built; `defpath` is the definition path of its container."""

    def __init__(self, parent_elem, name, defpath, dest, vendor_base):
        self.defpath, self.vbase = defpath, vendor_base
        self.elem = _el(parent_elem, "ECUC-CONTAINER-VALUE")
        _el(self.elem, "SHORT-NAME", name)
        _el(self.elem, "DEFINITION-REF", defpath, DEST=dest)
        self._params = self._refs = self._subs = None

    def param(self, name, kind, value, vendor=False):
        if self._params is None:
            self._params = _el(self.elem, "PARAMETER-VALUES")
        if kind == "bool":
            value = "true" if value else "false"
        base = self.vbase if vendor else self.defpath
        tag = "ECUC-NUMERICAL-PARAM-VALUE" if kind in ("int", "bool", "float") else "ECUC-TEXTUAL-PARAM-VALUE"
        p = _el(self._params, tag)
        _el(p, "DEFINITION-REF", f"{base}/{name}", DEST=_DEST[kind])
        _el(p, "VALUE", value)

    def ref(self, name, target_path, target_dest, vendor=False):
        if self._refs is None:
            self._refs = _el(self.elem, "REFERENCE-VALUES")
        r = _el(self._refs, "ECUC-REFERENCE-VALUE")
        _el(r, "DEFINITION-REF", f"{self.vbase if vendor else self.defpath}/{name}",
            DEST="ECUC-REFERENCE-DEF")
        _el(r, "VALUE-REF", target_path, DEST=target_dest)

    def sub(self, name, defname, dest="ECUC-PARAM-CONF-CONTAINER-DEF", vendor_base=None):
        if self._subs is None:
            self._subs = _el(self.elem, "SUB-CONTAINERS")
        return _Container(self._subs, name, f"{self.defpath}/{defname}", dest,
                          vendor_base or f"{self.vbase}/{defname}")


class _Module:
    def __init__(self, pkg_elems, module, official=True):
        mod = _el(pkg_elems, "ECUC-MODULE-CONFIGURATION-VALUES")
        _el(mod, "SHORT-NAME", module)
        base = f"{OFFICIAL if official else VENDOR}/{module}"
        _el(mod, "DEFINITION-REF", base, DEST="ECUC-MODULE-DEF")
        _el(mod, "ECUC-DEF-EDITION", "R26-11" if official else "Sujet1-0.1")
        self.containers = _el(mod, "CONTAINERS")
        self.base, self.vbase, self.module = base, f"{VENDOR}/{module}", module

    def container(self, name, defname):
        return _Container(self.containers, name, f"{self.base}/{defname}",
                          "ECUC-PARAM-CONF-CONTAINER-DEF", f"{self.vbase}/{defname}")

    def path(self, name):
        return f"{VALUES_PKG}/{self.module}/{name}"


def to_arxml(cfg):
    """Return the ARXML text for a validated-or-not configuration dictionary."""
    ET.register_namespace("", NS)
    ET.register_namespace("xsi", XSI)
    root = ET.Element(_q("AUTOSAR"), {f"{{{XSI}}}schemaLocation": f"{NS} AUTOSAR_00055.xsd"})
    pk = _el(_el(root, "AR-PACKAGES"), "AR-PACKAGE")
    _el(pk, "SHORT-NAME", "Sujet1")
    pk2 = _el(_el(pk, "AR-PACKAGES"), "AR-PACKAGE")
    _el(pk2, "SHORT-NAME", "Ecuc")
    elems = _el(pk2, "ELEMENTS")

    det = cfg.get("det", {})
    dev_err = det.get("dev_error_detect", True)

    # Det: the official DetGeneral has no parameter, the project flags are vendor parameters
    m = _Module(elems, "Det")
    c = m.container("DetGeneral", "DetGeneral")
    if "dev_error_detect" in det:
        c.param("DetDevErrorDetect", "bool", det["dev_error_detect"], vendor=True)
    if "buffer_size" in det:
        c.param("DetBufferSize", "int", det["buffer_size"], vendor=True)

    # Mcu
    m = _Module(elems, "Mcu")
    c = m.container("McuGeneralConfiguration", "McuGeneralConfiguration")
    c.param("McuDevErrorDetect", "bool", dev_err)
    c.param("McuGetRamStateApi", "bool", False)
    c.param("McuInitClock", "bool", True)
    c.param("McuNoPll", "bool", False)
    c.param("McuPerformResetApi", "bool", False)
    c.param("McuTarget", "str", cfg["target"], vendor=True)
    c = m.container("McuModuleConfiguration", "McuModuleConfiguration")
    c.param("McuClockSrcFailureNotification", "enum", "DISABLED")
    c.param("McuNumberOfMcuModes", "int", 1)
    c.param("McuRamSectors", "int", 0)
    clk = cfg["mcu"]["clock"]
    k = c.sub("McuClockSettingConfig_0", "McuClockSettingConfig")
    k.param("McuClockSettingId", "int", 0)
    k.param("McuClockSource", "enum", clk["source"], vendor=True)
    if "hse_hz" in clk:
        k.param("McuHseHz", "int", clk["hse_hz"], vendor=True)
    r = k.sub("McuClockReferencePoint_SYSCLK", "McuClockReferencePoint")
    r.param("McuClockReferencePointFrequency", "float", f"{clk['sysclk_hz']}.0")
    c.sub("McuModeSettingConf_0", "McuModeSettingConf").param("McuMode", "int", 0)
    c = m.container("McuPublishedInformation", "McuPublishedInformation")
    c.sub("McuResetReasonConf_0", "McuResetReasonConf").param("McuResetReason", "int", 0)

    # Port
    m = _Module(elems, "Port")
    pins = cfg["port"]["pins"]
    c = m.container("PortGeneral", "PortGeneral")
    c.param("PortDevErrorDetect", "bool", dev_err)
    c.param("PortSetPinDirectionApi", "bool", False)
    c.param("PortSetPinModeApi", "bool", False)
    c = m.container("PortConfigSet", "PortConfigSet")
    pc = c.sub("PortContainer_0", "PortContainer")
    pc.param("PortNumberOfPortPins", "int", max(len(pins), 1))
    for n, p in enumerate(pins):
        c = pc.sub(p["name"], "PortPin")
        c.param("PortPinDirection", "enum", "PORT_PIN_OUT" if p["mode"] == "output" else "PORT_PIN_IN")
        c.param("PortPinDirectionChangeable", "bool", p.get("direction_changeable", False))
        c.param("PortPinId", "int", n)
        c.param("PortPinInitialMode", "enum",
                "PORT_PIN_MODE_ADC" if p["mode"] == "analog" else "PORT_PIN_MODE_DIO")
        c.param("PortPinLevelValue", "enum",
                "PORT_PIN_LEVEL_HIGH" if p.get("init") == "high" else "PORT_PIN_LEVEL_LOW")
        c.param("PortPinMode", "enum", "PORT_PIN_MODE_ADC" if p["mode"] == "analog" else "PORT_PIN_MODE_DIO")
        c.param("PortPinModeChangeable", "bool", False)
        c.param("PortPinPin", "str", p["pin"], vendor=True)
        c.param("PortPinGpioMode", "enum", p["mode"], vendor=True)
        for key, nm in (("otype", "PortPinOutputType"), ("speed", "PortPinSpeed"),
                        ("pull", "PortPinPull"), ("init", "PortPinInitLevel")):
            if key in p:
                c.param(nm, "enum", p[key], vendor=True)
        if "af" in p:
            c.param("PortPinAlternateFunction", "int" if isinstance(p["af"], int) else "str",
                    p["af"], vendor=True)
    port_path = {p["name"]: f"{VALUES_PKG}/Port/PortConfigSet/PortContainer_0/{p['name']}" for p in pins}
    pin_text = {p["name"]: p["pin"] for p in pins}

    # Dio: DioPortId = port letter index, DioChannelId = pin number (same pin as the Port pin)
    m = _Module(elems, "Dio")
    c = m.container("DioGeneral", "DioGeneral")
    c.param("DioDevErrorDetect", "bool", dev_err)
    c.param("DioFlipChannelApi", "bool", False)
    c.param("DioMaskedWritePortApi", "bool", False)
    cs = m.container("DioConfig", "DioConfig")
    ports = {}
    for ch in cfg["dio"]["channels"]:
        mt = re.match(r"^P([A-Z])([0-9]{1,2})$", pin_text.get(ch["pin"], ""))
        pid, cid = (ord(mt.group(1)) - 65, int(mt.group(2))) if mt else (0, 0)
        if pid not in ports:
            ports[pid] = cs.sub(f"DioPort_{chr(65 + pid)}", "DioPort")
            ports[pid].param("DioPortId", "int", pid)
        d = ports[pid].sub(ch["name"], "DioChannel")
        d.param("DioChannelId", "int", cid)
        if ch["pin"] in port_path:
            d.ref("DioChannelPortPinRef", port_path[ch["pin"]], "ECUC-CONTAINER-VALUE", vendor=True)

    # Os
    _export_os(elems, cfg["os"])
    ET.indent(root, space="  ")
    return '<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root, encoding="unicode") + "\n"


def _export_os(elems, os_cfg):
    m = _Module(elems, "Os", True)
    P = m.path
    hooks = os_cfg.get("hooks", {})
    tasks = os_cfg["tasks"]

    c = m.container("OsOS", "OsOS")
    c.param("OsLockTrustedFunctionCall", "bool", True)
    c.param("OsScalabilityClass", "enum", "SC1")
    c.param("OsStackMonitoring", "bool", os_cfg.get("stack_check", True))
    c.param("OsStatus", "enum", "EXTENDED")
    c.param("OsUseArti", "bool", False)
    c.param("OsUseGetServiceId", "bool", False)
    c.param("OsUseParameterAccess", "bool", False)
    c.param("OsUseResScheduler", "bool", True)
    c.param("OsTickHz", "int", os_cfg["tick_hz"], vendor=True)
    h = c.sub("OsHooks", "OsHooks")
    for nm, key, dflt in (("OsErrorHook", "error", False), ("OsPostTaskHook", "post_task", False),
                          ("OsPreTaskHook", "pre_task", False), ("OsShutdownHook", "shutdown", False),
                          ("OsStartupHook", "startup", True)):
        h.param(nm, "bool", hooks.get(key, dflt))

    for mode in os_cfg.get("app_modes", ["OSDEFAULTAPPMODE"]):
        m.container(mode, "OsAppMode")
    for ev in os_cfg.get("events", []):
        m.container(ev, "OsEvent")

    c = m.container("OS_COUNTER_SYSTEM", "OsCounter")        # predefined, SysTick driven
    c.param("OsCounterMaxAllowedValue", "int", 0xFFFFFFFF)
    c.param("OsCounterMinCycle", "int", 1)
    c.param("OsCounterTicksPerBase", "int", 1)
    c.param("OsCounterType", "enum", "HARDWARE")
    for k in os_cfg.get("counters", []):
        c = m.container(k["name"], "OsCounter")
        c.param("OsCounterMaxAllowedValue", "int", k["max_allowed_value"])
        c.param("OsCounterMinCycle", "int", k.get("min_cycle", 1))      # mandatory in the SWS
        c.param("OsCounterTicksPerBase", "int", k.get("ticks_per_base", 1))
        c.param("OsCounterType", "enum", "SOFTWARE")

    # resources are referenced from the tasks / ISRs that use them
    res_of_task, res_of_isr = {}, {}
    for r in os_cfg.get("resources", []):
        for tn in r.get("tasks", []):
            res_of_task.setdefault(tn, []).append(r["name"])
        for isr in r.get("isrs", []):
            res_of_isr.setdefault(isr, []).append(r["name"])
    for r in os_cfg.get("internal_resources", []):
        for tn in r["tasks"]:
            res_of_task.setdefault(tn, []).append(r["name"])

    for t in tasks:
        c = m.container(t["name"], "OsTask")
        c.param("OsTaskActivation", "int", t.get("max_activations", 1))
        c.param("OsTaskPriority", "int", t["priority"])
        c.param("OsTaskSchedule", "enum", "NON" if t.get("schedule", "full") == "non" else "FULL")
        c.param("OsTaskEntryName", "func", t["entry"], vendor=True)
        if "stack_words" in t:
            c.param("OsTaskStackWords", "int", t["stack_words"], vendor=True)
        for e in t.get("events", []):
            c.ref("OsTaskEventRef", P(e), "ECUC-CONTAINER-VALUE")
        for rn in res_of_task.get(t["name"], []):
            c.ref("OsTaskResourceRef", P(rn), "ECUC-CONTAINER-VALUE")
        if t.get("autostart"):
            a = c.sub("OsTaskAutostart", "OsTaskAutostart")
            for mode in t.get("app_modes", ["OSDEFAULTAPPMODE"]):
                a.ref("OsTaskAppModeRef", P(mode), "ECUC-CONTAINER-VALUE")

    for a in os_cfg.get("alarms", []):
        c = m.container(a["name"], "OsAlarm")
        c.ref("OsAlarmCounterRef", P(a.get("counter", "OS_COUNTER_SYSTEM")), "ECUC-CONTAINER-VALUE")
        act = c.sub("OsAlarmAction", "OsAlarmAction", "ECUC-CHOICE-CONTAINER-DEF")
        kind = a.get("action", "activate_task")
        if kind == "activate_task":
            s = act.sub("OsAlarmActivateTask", "OsAlarmActivateTask")
            s.ref("OsAlarmActivateTaskRef", P(a["task"]), "ECUC-CONTAINER-VALUE")
        elif kind == "set_event":
            s = act.sub("OsAlarmSetEvent", "OsAlarmSetEvent")
            s.ref("OsAlarmSetEventTaskRef", P(a["task"]), "ECUC-CONTAINER-VALUE")
            s.ref("OsAlarmSetEventRef", P(a["event"]), "ECUC-CONTAINER-VALUE")
        elif kind == "callback":
            s = act.sub("OsAlarmCallback", "OsAlarmCallback")
            s.param("OsAlarmCallbackName", "func", a["callback"])
        else:
            s = act.sub("OsAlarmIncrementCounter", "OsAlarmIncrementCounter")
            s.ref("OsAlarmIncrementCounterRef", P(a["target_counter"]), "ECUC-CONTAINER-VALUE")
        if a.get("autostart"):
            s = c.sub("OsAlarmAutostart", "OsAlarmAutostart")
            s.param("OsAlarmAlarmTime", "int", a.get("offset", 0))
            s.param("OsAlarmCycleTime", "int", a.get("cycle", 0))
            s.param("OsAlarmAutostartType", "enum", a.get("autostart_type", "relative").upper())
            for mode in a.get("app_modes", ["OSDEFAULTAPPMODE"]):
                s.ref("OsAlarmAppModeRef", P(mode), "ECUC-CONTAINER-VALUE")

    for i in os_cfg.get("isrs", []):
        c = m.container(i["name"], "OsIsr")
        c.param("OsIsrCategory", "enum", f"CATEGORY_{i['category']}")
        c.param("OsIsrIrq", "str", i["irq"], vendor=True)
        if "vector" in i:
            c.param("OsIsrVector", "str", i["vector"], vendor=True)
        if "priority" in i:
            c.param("OsIsrPriority", "int", i["priority"], vendor=True)
        for rn in res_of_isr.get(i["name"], []):
            c.ref("OsIsrResourceRef", P(rn), "ECUC-CONTAINER-VALUE")

    for r in os_cfg.get("resources", []):
        c = m.container(r["name"], "OsResource")
        c.param("OsResourceProperty", "enum", "STANDARD")
    for r in os_cfg.get("internal_resources", []):
        c = m.container(r["name"], "OsResource")
        c.param("OsResourceProperty", "enum", "INTERNAL")

    for st in os_cfg.get("schedule_tables", []):
        c = m.container(st["name"], "OsScheduleTable")
        c.param("OsScheduleTableDuration", "int", st["duration"])
        c.param("OsScheduleTableRepeating", "bool", st.get("repeating", False))
        c.ref("OsScheduleTableCounterRef", P(st.get("counter", "OS_COUNTER_SYSTEM")),
              "ECUC-CONTAINER-VALUE")
        auto = st.get("autostart")
        if auto:
            s = c.sub("OsScheduleTableAutostart", "OsScheduleTableAutostart")
            s.param("OsScheduleTableAutostartType", "enum", auto["type"].upper())
            s.param("OsScheduleTableStartValue", "int", auto["start"])
            for mode in auto.get("app_modes", ["OSDEFAULTAPPMODE"]):
                s.ref("OsScheduleTableAppModeRef", P(mode), "ECUC-CONTAINER-VALUE")
        for n, ep in enumerate(st["expiry_points"]):
            e = c.sub(f"{st['name']}_EP{n}", "OsScheduleTableExpiryPoint")
            e.param("OsScheduleTblExpPointOffset", "int", ep["offset"])
            for k, ac in enumerate(ep["actions"]):
                if ac.get("event") is None:
                    s = e.sub(f"ACT{k}", "OsScheduleTableTaskActivation")
                    s.ref("OsScheduleTableActivateTaskRef", P(ac["task"]), "ECUC-CONTAINER-VALUE")
                else:
                    s = e.sub(f"EVT{k}", "OsScheduleTableEventSetting")
                    s.ref("OsScheduleTableSetEventTaskRef", P(ac["task"]), "ECUC-CONTAINER-VALUE")
                    s.ref("OsScheduleTableSetEventRef", P(ac["event"]), "ECUC-CONTAINER-VALUE")


# --------------------------------------------------------------------------- reader
def _local(tag):
    return tag.rsplit("}", 1)[-1]


def _last(path):
    return (path or "").strip().rsplit("/", 1)[-1]


class _Node:
    def __init__(self, elem):
        self.name = _text(elem, "SHORT-NAME")
        self.defname = _last(_text(elem, "DEFINITION-REF"))
        self.params, self.refs, self.subs = {}, {}, []
        for ch in elem:
            tag = _local(ch.tag)
            if tag == "PARAMETER-VALUES":
                for pv in ch:
                    d = pv.find(_q("DEFINITION-REF"))
                    v = pv.find(_q("VALUE"))
                    if d is None or v is None:
                        raise ArxmlError(f"{self.name}: parameter value without DEFINITION-REF/VALUE")
                    dest = d.get("DEST", "")
                    self.params[_last(d.text)] = _convert((v.text or "").strip(), dest, self.name,
                                                          _last(d.text))
            elif tag == "REFERENCE-VALUES":
                for rv in ch:
                    d = rv.find(_q("DEFINITION-REF"))
                    v = rv.find(_q("VALUE-REF"))
                    if d is None or v is None:
                        raise ArxmlError(f"{self.name}: reference value without DEFINITION-REF/VALUE-REF")
                    self.refs.setdefault(_last(d.text), []).append(_last(v.text))
            elif tag == "SUB-CONTAINERS":
                self.subs.extend(_Node(c) for c in ch)

    def sub(self, defname):
        found = [s for s in self.subs if s.defname == defname]
        return found[0] if found else None

    def subs_of(self, defname):
        return [s for s in self.subs if s.defname == defname]

    def get(self, key, default=None):
        return self.params.get(key, default)

    def one_ref(self, key):
        r = self.refs.get(key)
        return r[0] if r else None


def _text(elem, tag):
    e = elem.find(_q(tag))
    if e is None or not (e.text or "").strip():
        raise ArxmlError(f"missing <{tag}> in an ECUC element")
    return e.text.strip()


def _convert(text, dest, owner, param):
    try:
        if dest == "ECUC-INTEGER-PARAM-DEF":
            return int(text, 0)
        if dest == "ECUC-BOOLEAN-PARAM-DEF":
            if text.lower() in ("true", "1"):
                return True
            if text.lower() in ("false", "0"):
                return False
            raise ValueError(text)
    except ValueError:
        raise ArxmlError(f"{owner}.{param}: invalid value '{text}' for {dest}") from None
    return text


def _modules(root):
    mods = {}
    for mod in root.iter(_q("ECUC-MODULE-CONFIGURATION-VALUES")):
        name = _last(_text(mod, "DEFINITION-REF"))
        cont = mod.find(_q("CONTAINERS"))
        nodes = [_Node(c) for c in cont] if cont is not None else []
        mods.setdefault(name, []).extend(nodes)      # split configurations are merged
    return mods


def from_arxml(path):
    """Parse an ARXML file and return the cfggen configuration dictionary."""
    try:
        root = ET.parse(path).getroot()
    except (ET.ParseError, OSError) as exc:
        raise ArxmlError(str(exc)) from None
    if _local(root.tag) != "AUTOSAR":
        raise ArxmlError("root element is not AUTOSAR")
    mods = _modules(root)
    for need in ("Det", "Mcu", "Port", "Dio", "Os"):
        if need not in mods:
            raise ArxmlError(f"no ECUC-MODULE-CONFIGURATION-VALUES for module {need}")

    cfg = {}
    mcu_g = next((n for n in mods["Mcu"] if n.defname == "McuGeneralConfiguration"), None)
    if mcu_g is None or "McuTarget" not in mcu_g.params:
        raise ArxmlError("Mcu/McuGeneralConfiguration/McuTarget (vendor parameter) is missing")
    cfg["target"] = mcu_g.get("McuTarget")
    det = {}
    g = next((n for n in mods["Det"] if n.defname == "DetGeneral"), None)
    if g is not None:
        if "DetDevErrorDetect" in g.params:
            det["dev_error_detect"] = g.get("DetDevErrorDetect")
        if "DetBufferSize" in g.params:
            det["buffer_size"] = g.get("DetBufferSize")
    cfg["det"] = det

    mc = next((n for n in mods["Mcu"] if n.defname == "McuModuleConfiguration"), None)
    ks = mc.subs_of("McuClockSettingConfig") if mc is not None else []
    if not ks:
        raise ArxmlError("Mcu/McuModuleConfiguration/McuClockSettingConfig is missing")
    k = sorted(ks, key=lambda x: x.get("McuClockSettingId", 0))[0]
    rp = k.sub("McuClockReferencePoint")
    if rp is None or "McuClockReferencePointFrequency" not in rp.params:
        raise ArxmlError("McuClockSettingConfig needs a McuClockReferencePoint with a frequency")
    c = {"source": k.get("McuClockSource"),
         "sysclk_hz": int(float(rp.get("McuClockReferencePointFrequency")))}
    if "McuHseHz" in k.params:
        c["hse_hz"] = k.get("McuHseHz")
    cfg["mcu"] = {"clock": c}

    pins, by_pin = [], {}
    pcs = next((n for n in mods["Port"] if n.defname == "PortConfigSet"), None)
    found = [pp for pc in (pcs.subs_of("PortContainer") if pcs else []) for pp in pc.subs_of("PortPin")]
    for n in sorted(found, key=lambda x: x.get("PortPinId", 0)):
        mode = n.get("PortPinGpioMode")
        if mode is None:
            if n.get("PortPinInitialMode", "PORT_PIN_MODE_DIO") != "PORT_PIN_MODE_DIO":
                raise ArxmlError(f"{n.name}: only PORT_PIN_MODE_DIO is supported without PortPinGpioMode")
            mode = "output" if n.get("PortPinDirection") == "PORT_PIN_OUT" else "input"
        p = {"name": n.name, "pin": n.get("PortPinPin"), "mode": mode}
        for key, nm in (("otype", "PortPinOutputType"), ("speed", "PortPinSpeed"),
                        ("pull", "PortPinPull"), ("init", "PortPinInitLevel"),
                        ("af", "PortPinAlternateFunction")):
            if nm in n.params:
                p[key] = n.get(nm)
        if "init" not in p and mode == "output" and "PortPinLevelValue" in n.params:
            p["init"] = "high" if n.get("PortPinLevelValue") == "PORT_PIN_LEVEL_HIGH" else "low"
        if n.get("PortPinDirectionChangeable"):
            p["direction_changeable"] = True
        pins.append(p)
        by_pin[p["pin"]] = n.name
    cfg["port"] = {"pins": pins}

    channels = []
    dc = next((n for n in mods["Dio"] if n.defname == "DioConfig"), None)
    for port in (dc.subs_of("DioPort") if dc else []):
        for ch in port.subs_of("DioChannel"):
            pin = ch.one_ref("DioChannelPortPinRef")
            if pin is None:
                text = f"P{chr(65 + port.get('DioPortId', 0))}{ch.get('DioChannelId', 0)}"
                pin = by_pin.get(text)
                if pin is None:
                    raise ArxmlError(f"{ch.name}: no Port pin on {text}")
            channels.append({"name": ch.name, "pin": pin})
    cfg["dio"] = {"channels": channels}
    cfg["os"] = _import_os(mods["Os"])
    return cfg


def _import_os(nodes):
    by = lambda d: [n for n in nodes if n.defname == d]          # noqa: E731
    oo = by("OsOS")
    if len(oo) != 1:
        raise ArxmlError("exactly one OsOS container is required")
    oo = oo[0]
    os_cfg = {"tick_hz": oo.get("OsTickHz"), "stack_check": oo.get("OsStackMonitoring", True)}
    if os_cfg["tick_hz"] is None:
        raise ArxmlError("OsOS.OsTickHz is missing")
    h = oo.sub("OsHooks")
    if h is not None:
        os_cfg["hooks"] = {key: h.get(nm, dflt) for key, nm, dflt in (
            ("startup", "OsStartupHook", True), ("shutdown", "OsShutdownHook", False),
            ("error", "OsErrorHook", False), ("pre_task", "OsPreTaskHook", False),
            ("post_task", "OsPostTaskHook", False))}
    os_cfg["app_modes"] = [n.name for n in by("OsAppMode")]
    os_cfg["events"] = [n.name for n in by("OsEvent")]

    counters = []
    for n in by("OsCounter"):
        if n.name == "OS_COUNTER_SYSTEM":
            continue
        k = {"name": n.name, "max_allowed_value": n.get("OsCounterMaxAllowedValue")}
        if "OsCounterMinCycle" in n.params:
            k["min_cycle"] = n.get("OsCounterMinCycle")
        if "OsCounterTicksPerBase" in n.params:
            k["ticks_per_base"] = n.get("OsCounterTicksPerBase")
        counters.append(k)
    os_cfg["counters"] = counters

    res_kind = {n.name: n.get("OsResourceProperty", "STANDARD") for n in by("OsResource")}
    res_tasks = {n: [] for n in res_kind}
    res_isrs = {n: [] for n in res_kind}
    unknown = lambda who, ref: ArxmlError(f"{who}: reference to unknown resource '{ref}'")  # noqa: E731

    tasks = []
    for n in by("OsTask"):
        t = {"name": n.name, "entry": n.get("OsTaskEntryName"), "priority": n.get("OsTaskPriority")}
        if n.get("OsTaskActivation", 1) != 1:
            t["max_activations"] = n.get("OsTaskActivation")
        if n.get("OsTaskSchedule", "FULL") == "NON":
            t["schedule"] = "non"
        if "OsTaskStackWords" in n.params:
            t["stack_words"] = n.get("OsTaskStackWords")
        if n.refs.get("OsTaskEventRef"):
            t["events"] = list(n.refs["OsTaskEventRef"])
        a = n.sub("OsTaskAutostart")
        if a is not None:
            t["autostart"] = True
            t["app_modes"] = list(a.refs.get("OsTaskAppModeRef", []))
        for rn in n.refs.get("OsTaskResourceRef", []):
            if rn not in res_tasks:
                raise unknown(n.name, rn)
            res_tasks[rn].append(n.name)
        tasks.append(t)
    os_cfg["tasks"] = tasks

    isrs = []
    for n in by("OsIsr"):
        cat = n.get("OsIsrCategory", "")
        if cat not in ("CATEGORY_1", "CATEGORY_2"):
            raise ArxmlError(f"{n.name}: OsIsrCategory must be CATEGORY_1 or CATEGORY_2")
        i = {"name": n.name, "category": int(cat[-1]), "irq": n.get("OsIsrIrq")}
        if "OsIsrVector" in n.params:
            i["vector"] = n.get("OsIsrVector")
        if "OsIsrPriority" in n.params:
            i["priority"] = n.get("OsIsrPriority")
        for rn in n.refs.get("OsIsrResourceRef", []):
            if rn not in res_isrs:
                raise unknown(n.name, rn)
            res_isrs[rn].append(n.name)
        isrs.append(i)
    os_cfg["isrs"] = isrs

    resources, internal = [], []
    for name, kind in res_kind.items():
        if kind == "INTERNAL":
            internal.append({"name": name, "tasks": res_tasks[name]})
        elif kind == "STANDARD":
            r = {"name": name}
            if res_tasks[name]:
                r["tasks"] = res_tasks[name]
            if res_isrs[name]:
                r["isrs"] = res_isrs[name]
            resources.append(r)
        else:
            raise ArxmlError(f"{name}: OsResourceProperty {kind} is not supported (LINKED)")
    os_cfg["resources"], os_cfg["internal_resources"] = resources, internal

    alarms = []
    for n in by("OsAlarm"):
        a = {"name": n.name}
        ctr = n.one_ref("OsAlarmCounterRef")
        if ctr and ctr != "OS_COUNTER_SYSTEM":
            a["counter"] = ctr
        act = n.sub("OsAlarmAction")
        if act is None or len(act.subs) != 1:
            raise ArxmlError(f"{n.name}: OsAlarmAction must hold exactly one action container")
        s = act.subs[0]
        if s.defname == "OsAlarmActivateTask":
            a["task"] = s.one_ref("OsAlarmActivateTaskRef")
        elif s.defname == "OsAlarmSetEvent":
            a.update(action="set_event", task=s.one_ref("OsAlarmSetEventTaskRef"),
                     event=s.one_ref("OsAlarmSetEventRef"))
        elif s.defname == "OsAlarmCallback":
            a.update(action="callback", callback=s.get("OsAlarmCallbackName"))
        elif s.defname == "OsAlarmIncrementCounter":
            a.update(action="increment_counter", target_counter=s.one_ref("OsAlarmIncrementCounterRef"))
        else:
            raise ArxmlError(f"{n.name}: unsupported alarm action {s.defname}")
        au = n.sub("OsAlarmAutostart")
        if au is not None:
            a["autostart"] = True
            a["offset"] = au.get("OsAlarmAlarmTime", 0)
            a["cycle"] = au.get("OsAlarmCycleTime", 0)
            a["autostart_type"] = au.get("OsAlarmAutostartType", "RELATIVE").lower()
            a["app_modes"] = list(au.refs.get("OsAlarmAppModeRef", []))
        alarms.append(a)
    os_cfg["alarms"] = alarms

    tables = []
    for n in by("OsScheduleTable"):
        st = {"name": n.name, "duration": n.get("OsScheduleTableDuration"),
              "repeating": n.get("OsScheduleTableRepeating", False)}
        ctr = n.one_ref("OsScheduleTableCounterRef")
        if ctr and ctr != "OS_COUNTER_SYSTEM":
            st["counter"] = ctr
        au = n.sub("OsScheduleTableAutostart")
        if au is not None:
            kind = au.get("OsScheduleTableAutostartType", "RELATIVE")
            if kind == "SYNCHRON":
                raise ArxmlError(f"{n.name}: SYNCHRON autostart is not supported (SC2/SC4 only)")
            st["autostart"] = {"type": kind.lower(), "start": au.get("OsScheduleTableStartValue"),
                               "app_modes": list(au.refs.get("OsScheduleTableAppModeRef", []))}
        eps = []
        for e in n.subs_of("OsScheduleTableExpiryPoint"):
            acts = []
            for s in e.subs:
                if s.defname == "OsScheduleTableTaskActivation":
                    acts.append({"task": s.one_ref("OsScheduleTableActivateTaskRef")})
                elif s.defname == "OsScheduleTableEventSetting":
                    acts.append({"task": s.one_ref("OsScheduleTableSetEventTaskRef"),
                                 "event": s.one_ref("OsScheduleTableSetEventRef")})
            eps.append({"offset": e.get("OsScheduleTblExpPointOffset"), "actions": acts})
        st["expiry_points"] = sorted(eps, key=lambda x: x["offset"]) if eps else eps
        tables.append(st)
    os_cfg["schedule_tables"] = tables

    for k in ("app_modes", "events", "counters", "resources", "internal_resources", "isrs",
              "alarms", "schedule_tables"):
        if not os_cfg[k]:
            del os_cfg[k]
    return os_cfg

#!/usr/bin/env python3
"""cfggen GUI - graphical editor for the Sujet 1 configuration (PyQt6).

    python Tools/cfggen/gui.py [config.yaml | config.arxml]

Edits the same configuration dictionary that cfggen loads (YAML or ARXML ECUC values), checks
it live with cfggen's own schema and semantic checks, and generates the C files. Nothing here
duplicates a rule: every message in the "Problems" panel comes from cfggen.
"""
import copy
import json
import re
import sys
from pathlib import Path

import yaml
from PyQt6.QtCore import QObject, Qt, QTimer, pyqtSignal
from PyQt6.QtGui import QAction, QBrush, QColor, QKeySequence
from PyQt6.QtWidgets import (QAbstractItemView, QApplication, QCheckBox, QComboBox, QFileDialog,
                             QFormLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit, QListWidget,
                             QListWidgetItem, QMainWindow, QMessageBox, QPlainTextEdit,
                             QPushButton, QSpinBox, QSplitter, QStyledItemDelegate, QTableWidget,
                             QTableWidgetItem, QTabWidget, QVBoxLayout, QWidget)

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arxml  # noqa: E402
import cfggen  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_CONFIG = ROOT / "Config" / "yaml" / "config_default.yaml"
INT_RE = re.compile(r"^-?\d+$")


# ------------------------------------------------------------------------------ document
def walk(node, path, create=False):
    """Follow a path of dict keys / list indices; return None when it does not exist."""
    for key in path:
        if isinstance(key, int):
            if not isinstance(node, list) or key >= len(node):
                return None
            node = node[key]
        else:
            if key not in node:
                if not create:
                    return None
                node[key] = {}
            node = node[key]
    return node


class Document(QObject):
    changed = pyqtSignal()
    structure_changed = pyqtSignal()

    def __init__(self):
        super().__init__()
        self.cfg = {}
        self.path = None
        self.dirty = False

    def load(self, path):
        self.cfg = cfggen.load_config(path)
        if not isinstance(self.cfg, dict):
            raise ValueError("configuration must be a mapping")
        self.path, self.dirty = Path(path), False
        self.structure_changed.emit()
        self.changed.emit()

    def new(self):
        self.cfg = cfggen.load_yaml(DEFAULT_CONFIG)
        self.path, self.dirty = None, True
        self.structure_changed.emit()
        self.changed.emit()

    def save(self, path):
        path = Path(path)
        if path.suffix.lower() == ".arxml":
            text = arxml.to_arxml(self.cfg)
        else:
            text = yaml.safe_dump(self.cfg, sort_keys=False, default_flow_style=None, width=120)
        path.write_text(text, encoding="utf-8", newline="\n")
        self.path, self.dirty = path, False
        self.changed.emit()

    def set(self, path, value, drop_if=None):
        """Set cfg[path]; remove the key when value is None."""
        parent = walk(self.cfg, path[:-1], create=True)
        if value is None or value == drop_if:
            parent.pop(path[-1], None)
        else:
            parent[path[-1]] = value
        self.touch()

    def get(self, path, default=None):
        node = walk(self.cfg, path)
        return default if node is None else node

    def touch(self):
        self.dirty = True
        self.changed.emit()

    def names(self, what):
        os_cfg = self.cfg.get("os", {})
        if what == "tasks":
            return [t.get("name", "") for t in os_cfg.get("tasks", [])]
        if what == "events":
            return list(os_cfg.get("events", []))
        if what == "counters":
            return ["OS_COUNTER_SYSTEM"] + [c.get("name", "") for c in os_cfg.get("counters", [])]
        if what == "soft_counters":
            return [c.get("name", "") for c in os_cfg.get("counters", [])]
        if what == "pins":
            return [p.get("name", "") for p in self.cfg.get("port", {}).get("pins", [])]
        if what == "modes":
            return list(os_cfg.get("app_modes", ["OSDEFAULTAPPMODE"]))
        return []


# ------------------------------------------------------------------------------ tables
class ComboDelegate(QStyledItemDelegate):
    def __init__(self, parent, items_fn, editable):
        super().__init__(parent)
        self.items_fn, self.editable = items_fn, editable

    def createEditor(self, parent, option, index):
        box = QComboBox(parent)
        box.setEditable(self.editable)
        box.addItems([""] + [i for i in self.items_fn() if i])
        return box

    def setEditorData(self, editor, index):
        editor.setCurrentText(index.data(Qt.ItemDataRole.EditRole) or "")

    def setModelData(self, editor, model, index):
        model.setData(index, editor.currentText(), Qt.ItemDataRole.EditRole)


def col(key, title, kind="str", opts=None, get=None, put=None, width=None):
    return dict(key=key, title=title, kind=kind, opts=opts, get=get, put=put, width=width)


class ListTable(QWidget):
    """Editable table bound to a list of dictionaries inside the configuration."""

    def __init__(self, doc, path, cols, new_row, parent=None):
        super().__init__(parent)
        self.doc, self.path, self.cols, self.new_row = doc, path, cols, new_row
        self.table = QTableWidget(0, len(cols))
        self.table.setHorizontalHeaderLabels([c["title"] for c in cols])
        self.table.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
        self.table.setSelectionMode(QAbstractItemView.SelectionMode.SingleSelection)
        self.table.verticalHeader().setDefaultSectionSize(24)
        self.table.horizontalHeader().setStretchLastSection(True)
        for i, c in enumerate(cols):
            if c["kind"] == "enum":
                self.table.setItemDelegateForColumn(
                    i, ComboDelegate(self.table, lambda o=c["opts"]: o, False))
            elif c["kind"] == "ref":
                self.table.setItemDelegateForColumn(
                    i, ComboDelegate(self.table, lambda o=c["opts"]: doc.names(o), True))
            if c["width"]:
                self.table.setColumnWidth(i, c["width"])
        self.table.itemChanged.connect(self._edited)
        bar = QHBoxLayout()
        for text, fn in (("Add", self.add), ("Remove", self.remove), ("Up", lambda: self.move(-1)),
                         ("Down", lambda: self.move(1))):
            b = QPushButton(text)
            b.clicked.connect(fn)
            bar.addWidget(b)
        bar.addStretch(1)
        lay = QVBoxLayout(self)
        lay.setContentsMargins(0, 0, 0, 0)
        lay.addLayout(bar)
        lay.addWidget(self.table)
        self._loading = False
        doc.structure_changed.connect(self.reload)

    # -- data access
    def rows(self):
        return self.doc.get(self.path, None) if self.path is not None else None

    def set_path(self, path):
        self.path = path
        self.reload()

    def reload(self):
        rows = self.rows() or []
        self._loading = True
        self.table.setRowCount(len(rows))
        for r, row in enumerate(rows):
            for c, spec in enumerate(self.cols):
                self.table.setItem(r, c, self._make_item(spec, row))
        self._loading = False
        self.setEnabled(self.path is not None)

    def _make_item(self, spec, row):
        value = spec["get"](row) if spec["get"] else row.get(spec["key"])
        item = QTableWidgetItem()
        if spec["kind"] == "bool":
            item.setFlags(item.flags() | Qt.ItemFlag.ItemIsUserCheckable)
            item.setCheckState(Qt.CheckState.Checked if value else Qt.CheckState.Unchecked)
        elif isinstance(value, list):
            item.setText(", ".join(str(v) for v in value))
        else:
            item.setText("" if value is None else str(value))
        return item

    def _edited(self, item):
        if self._loading:
            return
        rows = self.rows()
        row = rows[item.row()]
        spec = self.cols[item.column()]
        text = item.text().strip()
        kind = spec["kind"]
        if kind == "bool":
            value = True if item.checkState() == Qt.CheckState.Checked else None
        elif not text:
            value = None
        elif kind == "int":
            value = int(text) if INT_RE.match(text) else text     # text: schema reports it
        elif kind == "list":
            value = [t.strip() for t in text.split(",") if t.strip()] or None
        else:
            value = text
        if spec["put"]:
            spec["put"](row, value)
        elif value is None:
            row.pop(spec["key"], None)
        else:
            row[spec["key"]] = value
        self.doc.touch()

    # -- buttons
    def add(self):
        rows = self.doc.get(self.path)
        if rows is None:
            parent = walk(self.doc.cfg, self.path[:-1], create=True)
            parent[self.path[-1]] = rows = []
        n = len(rows) + 1
        rows.append(self.new_row(n))
        self.doc.touch()
        self.reload()
        self.table.selectRow(len(rows) - 1)

    def remove(self):
        r = self.table.currentRow()
        rows = self.rows()
        if rows is None or r < 0:
            return
        del rows[r]
        if not rows:
            walk(self.doc.cfg, self.path[:-1]).pop(self.path[-1], None)
        self.doc.touch()
        self.reload()

    def move(self, d):
        r, rows = self.table.currentRow(), self.rows()
        if rows is None or r < 0 or not 0 <= r + d < len(rows):
            return
        rows[r], rows[r + d] = rows[r + d], rows[r]
        self.doc.touch()
        self.reload()
        self.table.selectRow(r + d)


# custom accessors for nested values -------------------------------------------------------
def _auto_get(field):
    return lambda row: (row.get("autostart") or {}).get(field)


def _auto_put(field):
    def put(row, value):
        auto = row.get("autostart") or {}
        if value is None:
            auto.pop(field, None)
        else:
            auto[field] = value
        if auto:
            auto.setdefault("type", "relative")
            row["autostart"] = auto
        else:
            row.pop("autostart", None)
    return put


def _actions_get(row):
    return [a["task"] + (f":{a['event']}" if a.get("event") else "") for a in row.get("actions", [])
            if isinstance(a, dict) and "task" in a]


def _actions_put(row, value):
    acts = []
    for tok in value or []:
        task, _, ev = tok.partition(":")
        acts.append({"task": task.strip(), **({"event": ev.strip()} if ev.strip() else {})})
    row["actions"] = acts


def _upper(n, prefix):
    return f"{prefix}{n}"


class StrListEdit(QPlainTextEdit):
    """One name per line, bound to a list of strings."""

    def __init__(self, doc, path, hint):
        super().__init__()
        self.doc, self.path = doc, path
        self.setPlaceholderText(hint)
        self.setMaximumHeight(110)
        self._loading = False
        doc.structure_changed.connect(self.reload)
        self.textChanged.connect(self._edited)

    def reload(self):
        self._loading = True
        self.setPlainText("\n".join(self.doc.get(self.path, [])))
        self._loading = False

    def _edited(self):
        if self._loading:
            return
        names = [ln.strip() for ln in self.toPlainText().splitlines() if ln.strip()]
        self.doc.set(self.path, names or None)


# ------------------------------------------------------------------------------ tabs
def bind_check(doc, box, path, default):
    box.stateChanged.connect(lambda _s: doc.set(path, box.isChecked()))
    doc.structure_changed.connect(lambda: _set_quiet(box, doc.get(path, default)))


def _set_quiet(box, value):
    box.blockSignals(True)
    box.setChecked(bool(value))
    box.blockSignals(False)


def bind_line(doc, edit, path, numeric=False):
    def push():
        text = edit.text().strip()
        if not text:
            doc.set(path, None)
        else:
            doc.set(path, int(text) if numeric and INT_RE.match(text) else text)

    def pull():
        edit.blockSignals(True)
        edit.setText("" if doc.get(path) is None else str(doc.get(path)))
        edit.blockSignals(False)
    edit.editingFinished.connect(push)
    doc.structure_changed.connect(pull)


def general_tab(doc):
    w = QWidget()
    lay = QVBoxLayout(w)
    g = QGroupBox("Target, Det, Mcu clock")
    f = QFormLayout(g)
    target = QLineEdit()
    bind_line(doc, target, ("target",))
    f.addRow("target (device)", target)
    det = QCheckBox("dev_error_detect")
    bind_check(doc, det, ("det", "dev_error_detect"), True)
    f.addRow("Det", det)
    buf = QLineEdit()
    bind_line(doc, buf, ("det", "buffer_size"), True)
    f.addRow("Det buffer_size", buf)
    src = QComboBox()
    src.addItems(["HSE_PSI"])
    src.currentTextChanged.connect(lambda t: doc.set(("mcu", "clock", "source"), t))
    doc.structure_changed.connect(lambda: src.setCurrentText(doc.get(("mcu", "clock", "source"), "HSE_PSI")))
    f.addRow("clock source", src)
    hse = QLineEdit()
    hse.setPlaceholderText("device default (24000000)")
    bind_line(doc, hse, ("mcu", "clock", "hse_hz"), True)
    f.addRow("hse_hz", hse)
    sysclk = QComboBox()
    sysclk.setEditable(True)
    sysclk.addItems(["100000000", "144000000"])

    def push_sys(text):
        text = text.strip()
        doc.set(("mcu", "clock", "sysclk_hz"), int(text) if INT_RE.match(text) else text)
    sysclk.currentTextChanged.connect(push_sys)
    doc.structure_changed.connect(
        lambda: sysclk.setCurrentText(str(doc.get(("mcu", "clock", "sysclk_hz"), "")))
        if not sysclk.hasFocus() else None)
    f.addRow("sysclk_hz", sysclk)
    lay.addWidget(g)
    lay.addStretch(1)
    return w


def os_general_tab(doc):
    w = QWidget()
    lay = QVBoxLayout(w)
    g = QGroupBox("Kernel")
    f = QFormLayout(g)
    tick = QLineEdit()
    bind_line(doc, tick, ("os", "tick_hz"), True)
    f.addRow("tick_hz", tick)
    sc = QCheckBox("stack_check (canary)")
    bind_check(doc, sc, ("os", "stack_check"), True)
    f.addRow("", sc)
    lay.addWidget(g)
    h = QGroupBox("Hooks")
    hl = QHBoxLayout(h)
    for key, default in (("startup", True), ("shutdown", False), ("error", False),
                         ("pre_task", False), ("post_task", False)):
        b = QCheckBox(key)
        bind_check(doc, b, ("os", "hooks", key), default)
        hl.addWidget(b)
    lay.addWidget(h)
    row = QHBoxLayout()
    for title, key, hint in (("Application modes", "app_modes", "OSDEFAULTAPPMODE\nMODE_TEST"),
                             ("Events (one bit each)", "events", "EV_A\nEV_B")):
        box = QGroupBox(title)
        bl = QVBoxLayout(box)
        bl.addWidget(StrListEdit(doc, ("os", key), hint))
        row.addWidget(box)
    lay.addLayout(row)
    lay.addStretch(1)
    return w


PIN_MODES = ["input", "output", "alternate", "analog"]


def build_tabs(doc):
    tabs = QTabWidget()
    tabs.addTab(general_tab(doc), "General")
    tabs.addTab(ListTable(doc, ("port", "pins"), [
        col("name", "Name", width=130), col("pin", "Pin", width=60),
        col("mode", "Mode", "enum", PIN_MODES, width=90),
        col("otype", "Out type", "enum", ["push_pull", "open_drain"], width=90),
        col("speed", "Speed", "enum", ["low", "medium", "high", "very_high"], width=90),
        col("pull", "Pull", "enum", ["none", "up", "down"], width=70),
        col("af", "AF", width=60), col("init", "Init", "enum", ["low", "high"], width=60),
        col("direction_changeable", "Dir. chg.", "bool", width=70)],
        lambda n: {"name": f"PIN_{n}", "pin": "PA0", "mode": "input"}), "Port")
    tabs.addTab(ListTable(doc, ("dio", "channels"), [
        col("name", "Channel", width=200), col("pin", "Port pin name", "ref", "pins")],
        lambda n: {"name": f"DIO_{n}", "pin": ""}), "Dio")
    tabs.addTab(os_general_tab(doc), "Os")
    tabs.addTab(ListTable(doc, ("os", "tasks"), [
        col("name", "Name", width=150), col("entry", "Entry function", width=130),
        col("priority", "Prio", "int", width=50), col("max_activations", "Max act.", "int", width=65),
        col("schedule", "Schedule", "enum", ["full", "non"], width=70),
        col("stack_words", "Stack words", "int", width=85),
        col("events", "Events (a, b)", "list", width=120),
        col("autostart", "Autostart", "bool", width=70), col("app_modes", "App modes", "list")],
        lambda n: {"name": f"TASK_{n}", "entry": f"Task{n}", "priority": 1}), "Tasks")
    tabs.addTab(ListTable(doc, ("os", "alarms"), [
        col("name", "Name", width=140),
        col("action", "Action", "enum", ["activate_task", "set_event", "callback",
                                         "increment_counter"], width=115),
        col("task", "Task", "ref", "tasks", width=120), col("event", "Event", "ref", "events", width=90),
        col("callback", "Callback", width=100),
        col("target_counter", "Target counter", "ref", "soft_counters", width=110),
        col("counter", "Counter", "ref", "counters", width=110),
        col("offset", "Offset", "int", width=55), col("cycle", "Cycle", "int", width=55),
        col("autostart", "Autostart", "bool", width=65),
        col("autostart_type", "Type", "enum", ["relative", "absolute"], width=75),
        col("app_modes", "App modes", "list")],
        lambda n: {"name": f"ALARM_{n}", "task": ""}), "Alarms")
    tabs.addTab(ListTable(doc, ("os", "counters"), [
        col("name", "Name", width=170), col("max_allowed_value", "Max allowed value", "int", width=140),
        col("ticks_per_base", "Ticks per base", "int", width=110), col("min_cycle", "Min cycle", "int")],
        lambda n: {"name": f"COUNTER_{n}", "max_allowed_value": 65535}), "Counters")
    res = QWidget()
    rl = QVBoxLayout(res)
    for title, path, cols, mk in (
            ("Standard resources (ceiling = highest task priority of the users)", ("os", "resources"),
             [col("name", "Name", width=170), col("tasks", "Tasks (a, b)", "list", width=260),
              col("isrs", "Category 2 ISRs (a, b)", "list")],
             lambda n: {"name": f"RES_{n}", "tasks": []}),
            ("Internal resources (tasks of a group never preempt each other)", ("os", "internal_resources"),
             [col("name", "Name", width=170), col("tasks", "Tasks (a, b)", "list")],
             lambda n: {"name": f"INTRES_{n}", "tasks": []})):
        gb = QGroupBox(title)
        gl = QVBoxLayout(gb)
        gl.addWidget(ListTable(doc, path, cols, mk))
        rl.addWidget(gb)
    tabs.addTab(res, "Resources")
    tabs.addTab(ListTable(doc, ("os", "isrs"), [
        col("name", "Name", width=170), col("category", "Cat.", "int", width=45),
        col("irq", "IRQ", width=140), col("vector", "Vector (cat. 2)", width=150),
        col("priority", "Priority 1..14", "int")],
        lambda n: {"name": f"Isr_{n}", "category": 2, "irq": "", "vector": "", "priority": 1}), "ISRs")
    st = QWidget()
    sl = QVBoxLayout(st)
    split = QSplitter(Qt.Orientation.Vertical)
    tables = ListTable(doc, ("os", "schedule_tables"), [
        col("name", "Name", width=150), col("counter", "Counter", "ref", "counters", width=130),
        col("duration", "Duration", "int", width=70), col("repeating", "Repeating", "bool", width=70),
        col("start_type", "Autostart", "enum", ["relative", "absolute"], width=80,
            get=_auto_get("type"), put=_auto_put("type")),
        col("start", "Start", "int", width=55, get=_auto_get("start"), put=_auto_put("start")),
        col("start_modes", "Start modes", "list", get=_auto_get("app_modes"), put=_auto_put("app_modes"))],
        lambda n: {"name": f"ST_{n}", "duration": 10, "expiry_points": [
            {"offset": 0, "actions": [{"task": ""}]}]})
    points = ListTable(doc, None, [
        col("offset", "Offset", "int", width=80),
        col("actions", "Actions: TASK or TASK:EVENT, ...", "list", get=_actions_get, put=_actions_put)],
        lambda n: {"offset": 0, "actions": [{"task": ""}]})
    gb1, gb2 = QGroupBox("Schedule tables"), QGroupBox("Expiry points of the selected table")
    QVBoxLayout(gb1).addWidget(tables)
    QVBoxLayout(gb2).addWidget(points)
    split.addWidget(gb1)
    split.addWidget(gb2)
    sl.addWidget(split)

    def select():
        r = tables.table.currentRow()
        points.set_path(("os", "schedule_tables", r, "expiry_points") if r >= 0 and
                        doc.get(("os", "schedule_tables", r)) is not None else None)
    tables.table.itemSelectionChanged.connect(select)
    doc.structure_changed.connect(select)
    points.set_path(None)
    tabs.addTab(st, "Schedule tables")
    return tabs


# ------------------------------------------------------------------------------ main window
def check(cfg, device, schema):
    """Run cfggen's checks on a copy; return (model or None, Report)."""
    rep = cfggen.Report()
    cfg = copy.deepcopy(cfg)
    try:
        cfggen.check_schema(cfg, schema, rep)
        if rep.errors:
            return None, rep
        model = cfggen.build_model(cfg, device, rep)
    except Exception as exc:                                 # incomplete data while typing
        rep.error("INTERNAL", f"{type(exc).__name__}: {exc}")
        return None, rep
    return (None if rep.errors else model), rep


class MainWindow(QMainWindow):
    def __init__(self, path=None):
        super().__init__()
        self.resize(1180, 760)
        self.doc = Document()
        self.device = cfggen.load_yaml(cfggen.DEFAULT_DEVICE)
        self.schema = json.loads(Path(cfggen.DEFAULT_SCHEMA).read_text(encoding="utf-8"))
        self.model = None

        self.tabs = build_tabs(self.doc)
        self.problems = QListWidget()
        self.preview = QPlainTextEdit()
        self.preview.setReadOnly(True)
        self.preview.setLineWrapMode(QPlainTextEdit.LineWrapMode.NoWrap)
        self.fmt = QComboBox()
        self.fmt.addItems(["YAML", "ARXML"])
        self.fmt.currentIndexChanged.connect(self.refresh_preview)
        pv = QWidget()
        pl = QVBoxLayout(pv)
        pl.setContentsMargins(0, 0, 0, 0)
        top = QHBoxLayout()
        top.addWidget(QLabel("Preview"))
        top.addWidget(self.fmt)
        top.addStretch(1)
        pl.addLayout(top)
        pl.addWidget(self.preview)
        pb = QWidget()
        bl = QVBoxLayout(pb)
        bl.setContentsMargins(0, 0, 0, 0)
        bl.addWidget(QLabel("Problems (from cfggen)"))
        bl.addWidget(self.problems)
        right = QSplitter(Qt.Orientation.Vertical)
        right.addWidget(pv)
        right.addWidget(pb)
        main = QSplitter()
        main.addWidget(self.tabs)
        main.addWidget(right)
        main.setStretchFactor(0, 3)
        main.setStretchFactor(1, 2)
        self.setCentralWidget(main)

        self._timer = QTimer(self, singleShot=True, interval=250)
        self._timer.timeout.connect(self.revalidate)
        self.doc.changed.connect(self._timer.start)
        self.doc.changed.connect(self.update_title)
        self._menus()
        if path:
            self.open_file(path)
        else:
            self.doc.new()

    # -- menus
    def _menus(self):
        def act(menu, text, fn, key=None):
            a = QAction(text, self)
            a.triggered.connect(fn)
            if key:
                a.setShortcut(QKeySequence(key))
            menu.addAction(a)
            return a
        m = self.menuBar().addMenu("&File")
        act(m, "&New (default configuration)", self.on_new, "Ctrl+N")
        act(m, "&Open...", lambda: self.on_open(), "Ctrl+O")
        act(m, "&Save", self.on_save, "Ctrl+S")
        act(m, "Save &as...", self.on_save_as, "Ctrl+Shift+S")
        m.addSeparator()
        act(m, "&Generate C files", lambda _checked=False: self.on_generate_now(), "Ctrl+G")
        act(m, "Generate C files &to...", lambda _checked=False: self.on_generate(), "Ctrl+Shift+G")
        m.addSeparator()
        act(m, "&Quit", self.close, "Ctrl+Q")
        tb = self.addToolBar("Main")
        for text, fn in (("Open", self.on_open), ("Save", self.on_save),
                         ("Generate C files", self.on_generate_now)):
            a = QAction(text, self)
            a.triggered.connect(lambda _c=False, f=fn: f())
            tb.addAction(a)

    def update_title(self):
        name = self.doc.path.name if self.doc.path else "(new)"
        self.setWindowTitle(f"cfggen - {name}{' *' if self.doc.dirty else ''}")

    # -- validation / preview
    def revalidate(self):
        self.model, rep = check(self.doc.cfg, self.device, self.schema)
        self.problems.clear()
        for code, msg in rep.errors:
            it = QListWidgetItem(f"ERROR [{code}] {msg}")
            it.setForeground(QBrush(QColor("#c0392b")))
            self.problems.addItem(it)
        for code, msg in rep.warnings:
            it = QListWidgetItem(f"WARNING [{code}] {msg}")
            it.setForeground(QBrush(QColor("#b9770e")))
            self.problems.addItem(it)
        if not rep.errors and not rep.warnings:
            it = QListWidgetItem("Configuration valid")
            it.setForeground(QBrush(QColor("#1e8449")))
            self.problems.addItem(it)
        self.statusBar().showMessage(
            f"{len(rep.errors)} error(s), {len(rep.warnings)} warning(s)")
        self.refresh_preview()

    def refresh_preview(self):
        try:
            if self.fmt.currentText() == "YAML":
                text = yaml.safe_dump(self.doc.cfg, sort_keys=False, default_flow_style=None, width=120)
            else:
                text = arxml.to_arxml(self.doc.cfg)
        except Exception as exc:                              # incomplete data
            text = f"(preview unavailable: {type(exc).__name__}: {exc})"
        self.preview.setPlainText(text)

    # -- file actions
    def ask_discard(self):
        if not self.doc.dirty:
            return True
        r = QMessageBox.question(self, "Unsaved changes", "Discard the unsaved changes?")
        return r == QMessageBox.StandardButton.Yes

    def on_new(self):
        if self.ask_discard():
            self.doc.new()

    def open_file(self, path):
        try:
            self.doc.load(path)
        except Exception as exc:
            QMessageBox.critical(self, "Cannot open", str(exc))

    def on_open(self, path=None):
        if not self.ask_discard():
            return
        if path is None:
            path, _ = QFileDialog.getOpenFileName(
                self, "Open configuration", str(ROOT / "Config"),
                "Configuration (*.yaml *.yml *.arxml)")
        if path:
            self.open_file(path)

    def on_save(self):
        if self.doc.path is None:
            return self.on_save_as()
        return self._save(self.doc.path)

    def on_save_as(self):
        path, _ = QFileDialog.getSaveFileName(
            self, "Save configuration", str(self.doc.path or ROOT / "Config" / "yaml" / "config_new.yaml"),
            "YAML (*.yaml);;ARXML (*.arxml)")
        return self._save(path) if path else False

    def _save(self, path):
        try:
            self.doc.save(path)
            return True
        except Exception as exc:
            QMessageBox.critical(self, "Cannot save", str(exc))
            return False

    def default_out_dir(self):
        """examples/NN_name/config.* -> examples/NN_name/gen (what the example Makefile uses)."""
        if self.doc.path and self.doc.path.resolve().parent.parent == (ROOT / "examples"):
            return self.doc.path.resolve().parent / "gen"
        return ROOT / "Config" / "Generated"

    def on_generate_now(self):
        """One step: validate, save the configuration file, write the C files next to it."""
        self.on_generate(out_dir=str(self.default_out_dir()))

    def on_generate(self, out_dir=None):
        if not isinstance(out_dir, str):          # a QAction passes its "checked" flag
            out_dir = None
        self.revalidate()
        if self.model is None:
            QMessageBox.warning(self, "Generate", "The configuration has errors: see Problems.")
            return
        if self.doc.path is None or self.doc.dirty:
            if not self.on_save():
                return
        if out_dir is None:
            out_dir = QFileDialog.getExistingDirectory(self, "Output directory",
                                                       str(self.default_out_dir()))
        if not out_dir:
            return
        files = cfggen.render(self.model, Path(out_dir), self.doc.path)
        msg = f"{len(files)} files written to {out_dir}"
        self.statusBar().showMessage(msg)
        self.problems.insertItem(0, QListWidgetItem(msg))

    def closeEvent(self, event):
        if self.ask_discard():
            event.accept()
        else:
            event.ignore()


def main(argv=None):
    argv = sys.argv if argv is None else argv
    app = QApplication(argv)
    win = MainWindow(argv[1] if len(argv) > 1 else None)
    win.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())

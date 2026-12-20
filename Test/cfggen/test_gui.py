"""GUI tests (PyQt6, offscreen). Skipped when PyQt6 is not installed."""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "cfggen"))
try:
    from PyQt6.QtCore import Qt
    from PyQt6.QtWidgets import QApplication
    import gui
    HAVE_QT = True
except ImportError:
    HAVE_QT = False

CONFIG = ROOT / "examples" / "17_schedule_tables" / "config.yaml"


@unittest.skipUnless(HAVE_QT, "PyQt6 not installed")
class GuiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        self.win = gui.MainWindow(str(CONFIG))
        self.win.revalidate()

    def table(self, title):
        for i in range(self.win.tabs.count()):
            if self.win.tabs.tabText(i) == title:
                w = self.win.tabs.widget(i)
                return w if isinstance(w, gui.ListTable) else w.findChildren(gui.ListTable)[0]
        raise KeyError(title)

    def errors(self):
        return [self.win.problems.item(i).text() for i in range(self.win.problems.count())
                if self.win.problems.item(i).text().startswith("ERROR")]

    def test_loads_and_is_valid(self):
        self.assertEqual(self.errors(), [])
        self.assertEqual(self.table("Tasks").table.rowCount(), 5)

    def test_editing_a_cell_changes_the_configuration(self):
        t = self.table("Tasks")
        t.table.item(1, 2).setText("4")                       # EX_A priority
        self.assertEqual(self.win.doc.cfg["os"]["tasks"][1]["priority"], 4)
        self.assertTrue(self.win.doc.dirty)

    def test_invalid_value_is_reported_by_cfggen(self):
        self.table("Tasks").table.item(1, 2).setText("abc")
        self.win.revalidate()
        self.assertTrue(any("priority" in e for e in self.errors()), self.errors())
        self.table("Tasks").table.item(1, 2).setText("2")
        self.win.revalidate()
        self.assertEqual(self.errors(), [])

    def test_semantic_error_is_reported(self):
        self.table("Tasks").table.item(1, 1).setText("Ex_Init")   # duplicate entry function
        self.win.revalidate()
        self.assertTrue(any("DUPLICATE_ENTRY" in e for e in self.errors()), self.errors())

    def test_add_and_remove_rows(self):
        t = self.table("Tasks")
        t.add()
        self.assertEqual(len(self.win.doc.cfg["os"]["tasks"]), 6)
        t.table.selectRow(5)
        t.remove()
        self.assertEqual(len(self.win.doc.cfg["os"]["tasks"]), 5)

    def test_schedule_table_expiry_points_are_editable(self):
        tabw = self.win.tabs.widget(self.win.tabs.count() - 1)
        st = [w for w in tabw.findChildren(gui.ListTable) if w.cols[0]["key"] == "name"][0]
        st.table.selectRow(0)
        pts = [w for w in tabw.findChildren(gui.ListTable)
               if w.cols[0]["key"] == "offset"][0]
        self.assertEqual(pts.table.rowCount(), 3)
        pts.table.item(1, 0).setText("3")
        self.assertEqual(self.win.doc.cfg["os"]["schedule_tables"][0]["expiry_points"][1]["offset"], 3)
        pts.table.item(1, 1).setText("EX_B, EX_C")
        acts = self.win.doc.cfg["os"]["schedule_tables"][0]["expiry_points"][1]["actions"]
        self.assertEqual(acts, [{"task": "EX_B"}, {"task": "EX_C"}])

    def test_save_arxml_reload_and_generate(self):
        self.table("Tasks").table.item(1, 2).setText("3")
        with tempfile.TemporaryDirectory() as t:
            x = Path(t) / "c.arxml"
            self.win.doc.save(x)
            win2 = gui.MainWindow(str(x))
            win2.revalidate()
            self.assertEqual(win2.doc.cfg["os"]["tasks"][1]["priority"], 3)
            win2.on_generate(out_dir=str(Path(t) / "gen"))
            self.assertTrue((Path(t) / "gen" / "Os_Lcfg.c").is_file())

    def test_generate_now_writes_next_to_the_example(self):
        import shutil
        tmp = ROOT / "examples" / "_gui_tmp"
        shutil.copytree(CONFIG.parent, tmp, ignore=shutil.ignore_patterns("gen", "build"))
        try:
            win = gui.MainWindow(str(tmp / "config.yaml"))
            win.doc.set(("os", "tick_hz"), 1000)
            win.on_generate_now()
            self.assertTrue((tmp / "gen" / "Os_Cfg.h").is_file())
            self.assertFalse(win.doc.dirty)
        finally:
            shutil.rmtree(tmp)

    def _menu_action(self, text):
        return next(a for a in self.win.menuBar().actions()[0].menu().actions() if a.text() == text)

    def test_generate_to_menu_action_writes_c_files(self):
        with tempfile.TemporaryDirectory() as t:
            out_dir = Path(t) / "gen"
            with patch.object(gui.QFileDialog, "getExistingDirectory",
                              return_value=str(out_dir)) as choose_dir:
                self._menu_action("Generate C files &to...").trigger()
            choose_dir.assert_called_once()
            self.assertTrue((out_dir / "Os_Lcfg.c").is_file())

    def test_generate_menu_action_writes_next_to_the_config(self):
        import shutil
        tmp = ROOT / "examples" / "_gui_tmp2"
        shutil.copytree(CONFIG.parent, tmp, ignore=shutil.ignore_patterns("gen", "build"))
        try:
            win = gui.MainWindow(str(tmp / "config.yaml"))
            next(a for a in win.menuBar().actions()[0].menu().actions()
                 if a.text() == "&Generate C files").trigger()
            self.assertTrue((tmp / "gen" / "Os_Lcfg.c").is_file())
        finally:
            shutil.rmtree(tmp)

    def test_default_output_directory_follows_the_example(self):
        self.assertEqual(self.win.default_out_dir(), CONFIG.parent / "gen")

    def test_general_form_edits(self):
        self.win.doc.set(("os", "tick_hz"), 500)
        self.assertEqual(self.win.doc.cfg["os"]["tick_hz"], 500)


if __name__ == "__main__":
    unittest.main()

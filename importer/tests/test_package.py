"""The SlopDash Importer's package, checked: what REVIEW.md says it's made
of and never does.

    python -m unittest discover -s importer/tests -v
"""
import ast
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
IMPORTER = os.path.dirname(HERE)
REPO = os.path.dirname(IMPORTER)
sys.path.insert(0, IMPORTER)
import export_public  # noqa: E402
import sources  # noqa: E402
from slopdash_importer import pipeline  # noqa: E402

NETWORK = {"socket", "ssl", "urllib", "urllib2", "urllib3", "http", "httplib", "requests", "ftplib", "smtplib",
           "poplib", "imaplib", "telnetlib", "xmlrpc", "asyncio", "websocket", "websockets", "aiohttp"}


def imported_modules(path):
    with open(path, encoding="utf-8") as f:
        tree = ast.parse(f.read(), path)
    for n in ast.walk(tree):
        if isinstance(n, ast.Import):
            for a in n.names:
                yield a.name.split(".")[0]
        elif isinstance(n, ast.ImportFrom) and n.module and not n.level:
            yield n.module.split(".")[0]


class Sources(unittest.TestCase):
    def test_every_listed_file_exists(self):
        missing = [p for p in sources.all_files(REPO) if not os.path.isfile(os.path.join(REPO, *p.split("/")))]
        self.assertEqual(missing, [])

    def test_no_microsoft_files(self):
        theirs = export_public.recognised_hashes()
        for rel in sources.all_files(REPO):
            self.assertFalse(rel.lower().endswith(sources.FORBIDDEN_SUFFIXES), rel)
            self.assertNotIn(export_public.sha1(os.path.join(REPO, *rel.split("/"))), theirs, rel)

    def test_blades_only(self):
        """The importer asks for the Blades dashboard's files alone: 2.0.1888's
        and 2.0.6717's dash.xex (the user, 2026-11-05)."""
        m = export_public.json.load(open(os.path.join(IMPORTER, "slopdash_importer", "manifest.json"),
                                         encoding="utf-8"))
        self.assertEqual(sorted(m["sets"]), ["1888", "6717"])
        self.assertEqual(sorted({f["need"] for f in m["files"]}), ["recommended", "required"])
        self.assertEqual([f["name"] for f in m["files"] if f["set"] == "6717"], ["dash.xex"])

    def test_tools_import_only_listed_tools(self):
        """Every tool a listed tool imports is listed too (the exe and the
        export hold them all)."""
        listed = set(sources.TOOL_MODULES)
        tools = {n[:-3] for n in os.listdir(os.path.join(REPO, "tools")) if n.endswith(".py")}
        for m in sources.TOOL_MODULES:
            for dep in imported_modules(os.path.join(REPO, "tools", m + ".py")):
                if dep in tools:
                    self.assertIn(dep, listed, "%s imports %s, which isn't listed" % (m, dep))


class Export(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.out = os.path.join(cls.tmp.name, "export")
        cls.files = export_public.export(cls.out)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_listing_matches(self):
        with open(os.path.join(self.out, "SOURCES.sha1"), encoding="utf-8") as f:
            lines = f.read().splitlines()
        self.assertEqual(len(lines), len(self.files))
        for line in lines:
            digest, rel = line.split("  ", 1)
            self.assertEqual(export_public.sha1(os.path.join(self.out, *rel.split("/"))), digest, rel)

    def test_nothing_else_copied(self):
        on_disk = sorted(os.path.relpath(os.path.join(d, n), self.out).replace(os.sep, "/")
                         for d, _, ns in os.walk(self.out) for n in ns)
        self.assertEqual(on_disk, sorted(self.files + ["SOURCES.sha1"]))

    def test_no_network_code(self):
        for rel in self.files:
            if rel.endswith(".py"):
                used = set(imported_modules(os.path.join(self.out, *rel.split("/")))) & NETWORK
                self.assertEqual(used, set(), rel)

    def test_self_contained(self):
        """The copy's tools and the importer import on their own: no part of
        SlopDash outside the copy is needed (-I: no user site, no cwd)."""
        names = list(sources.TOOL_MODULES) + ["slopdash_importer.scan", "slopdash_importer.usb",
                                              "slopdash_importer.pipeline", "slopdash_importer.cli"]
        code = ("import sys; sys.path[:0] = [r'%s', r'%s']; import importlib\n"
                "for n in %r: importlib.import_module(n)\nprint('ok')"
                % (os.path.join(self.out, "tools"), os.path.join(self.out, "importer"), names))
        r = subprocess.run([sys.executable, "-I", "-c", code], capture_output=True, text=True, cwd=self.tmp.name)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("ok", r.stdout)


class SystemUpdate(unittest.TestCase):
    """2.0.6717's dash.xex read from the system update package itself
    ($SystemUpdate\su20076000_00000000, its $flash_dash.xex), as the user
    has it. The package is in the private repository's Assets only: skipped
    where it isn't."""
    PKG = os.path.join(REPO, "Assets", "2.0.6717.0", "2.0.6717.0", "$SystemUpdate", "su20076000_00000000")

    def setUp(self):
        if not os.path.isfile(self.PKG):
            self.skipTest("no 2.0.6717 system update package here")
        from slopdash_importer import scan
        self.scan = scan

    def test_found_inside_the_package(self):
        found = self.scan.scan([self.PKG])
        self.assertEqual(list(found), ["6717/dash.xex"])
        f = found["6717/dash.xex"]
        self.assertEqual(f.inner, "$flash_dash.xex")
        self.assertIn(export_public.hashlib.sha1(f.read()).hexdigest(), f.entry["sha1"])

    def test_found_inside_a_zipped_package(self):
        import zipfile
        with tempfile.TemporaryDirectory() as d:
            z = os.path.join(d, "update.zip")
            with zipfile.ZipFile(z, "w") as zz:
                zz.write(self.PKG, "$SystemUpdate/su20076000_00000000")
            found = self.scan.scan([z])
            self.assertEqual(len(found["6717/dash.xex"].read()), found["6717/dash.xex"].entry["size"])


class Workspace(unittest.TestCase):
    def test_refuses_a_folder_it_didnt_make(self):
        with tempfile.TemporaryDirectory() as d:
            precious = os.path.join(d, "letter.txt")
            with open(precious, "w") as f:
                f.write("keep me")
            with self.assertRaises(pipeline.BuildError):
                pipeline.clear_workspace(d)
            self.assertTrue(os.path.isfile(precious))
            pipeline.remove_workspace(d)            # (unmarked: left alone)
            self.assertTrue(os.path.isfile(precious))

    def test_empties_its_own(self):
        with tempfile.TemporaryDirectory() as d:
            work = os.path.join(d, "work")
            pipeline.clear_workspace(work)          # new: made and marked
            self.assertTrue(os.path.isfile(os.path.join(work, pipeline.WORK_MARK)))
            open(os.path.join(work, "old.bin"), "w").close()
            pipeline.clear_workspace(work)          # marked: emptied
            self.assertEqual(os.listdir(work), [pipeline.WORK_MARK])
            pipeline.remove_workspace(work)
            self.assertFalse(os.path.exists(work))

    def test_own_default_folder_from_an_older_build(self):
        """The importer's fixed folder, left unmarked by a build from before
        the mark, is still its own (refusing it locked those users out)."""
        old = pipeline.DEFAULT_WORK
        with tempfile.TemporaryDirectory() as d:
            pipeline.DEFAULT_WORK = os.path.join(d, "SlopDashImporter")
            try:
                os.makedirs(pipeline.DEFAULT_WORK)
                with open(os.path.join(pipeline.DEFAULT_WORK, "stage.json"), "w") as f:
                    f.write("{}")
                pipeline.clear_workspace(pipeline.DEFAULT_WORK)
                self.assertEqual(os.listdir(pipeline.DEFAULT_WORK), [pipeline.WORK_MARK])
            finally:
                pipeline.DEFAULT_WORK = old

    def test_refuses_a_file(self):
        with tempfile.TemporaryDirectory() as d:
            f = os.path.join(d, "f")
            open(f, "w").close()
            with self.assertRaises(pipeline.BuildError):
                pipeline.clear_workspace(f)


if __name__ == "__main__":
    unittest.main()

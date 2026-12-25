import tempfile
import unittest
import zipfile
from pathlib import Path

from mirror import publish
from package import build


class Distribution(unittest.TestCase):
    def test_sync(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            path = build(folder)
            with zipfile.ZipFile(path) as z:
                self.assertEqual(len(z.namelist()), 13)
                self.assertIn("AICookie/AGENTS.md", z.namelist())
                self.assertIsNone(z.testzip())
            store = {}
            publish(store.__setitem__, store.__getitem__, folder, "a"*40)
            self.assertEqual(len(store), 4)
            self.assertEqual(store["workbuddy/latest/"+path.name], path.read_bytes())
            store.clear()
            with self.assertRaises(RuntimeError):
                publish(store.__setitem__, lambda key: b"bad", folder, "b"*40)
            self.assertFalse(any("/latest/" in key for key in store))
            path.write_bytes(b"broken")
            with self.assertRaises(ValueError):
                publish(store.__setitem__, store.__getitem__, folder, "a"*40)

    def test_no_workshop_skill_in_download(self):
        with tempfile.TemporaryDirectory() as tmp:
            with zipfile.ZipFile(build(Path(tmp))) as z:
                skills = [key for key in z.namelist() if key.endswith("/SKILL.md")]
                self.assertEqual(skills, ["AICookie/skills/m1-create/SKILL.md"])
                for name in ["AICookie/AGENTS.md", *skills]:
                    self.assertIn(b"--launch", z.read(name))
                    self.assertNotIn(b"aicookie-christmas-workshop", z.read(name))

"""The public exporter must refuse binary/private data and unsafe paths."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec=importlib.util.spec_from_file_location('exporter',Path(__file__).resolve().parents[1]/'scripts/export_public_source.py')
exporter=importlib.util.module_from_spec(spec);spec.loader.exec_module(exporter)

class ExportBoundary(unittest.TestCase):
    def check(self,name,data,accepted=False):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);target=root/name
            if '..' not in Path(name).parts:
                target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
            with patch.object(exporter,'ROOT',root),patch.object(exporter.subprocess,'check_output',return_value=(name+'\0').encode()):
                if accepted:return exporter.checked_files()
                with self.assertRaises((ValueError,UnicodeError)):exporter.checked_files()
    def test_regular_source(self):
        self.assertEqual(len(self.check('src/host.cpp',b'int main(){}',True)[0]),1)
    def test_sdk_boilerplate(self):
        self.assertEqual(len(self.check('generated/rexglue.cmake',b'# SDK helper',True)[0]),1)
    def test_git_line_endings(self):
        self.assertEqual(self.check('src/header.h',b'hello\r\n',True)[0][0][1],b'hello\n')
    def test_game_guest_code(self):self.check('generated/guest.cpp',b'int guest(){}')
    def test_game_binary(self):self.check('game/default.xex',b'XEX2')
    def test_binary_disguised_as_source(self):self.check('src/host.cpp',b'abc\0xyz')
    def test_credential(self):self.check('src/host.cpp',('ghp_'+'a'*36).encode())
    def test_traversal(self):self.check('../outside.cpp',b'')
    def test_artwork_excluded(self):
        selected,excluded=self.check('docs/images/game.webp',b'RIFF\0',True)
        self.assertFalse(selected);self.assertEqual(len(excluded),1)

if __name__=='__main__':unittest.main()

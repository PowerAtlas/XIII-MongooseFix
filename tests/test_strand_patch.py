import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from tools import strand_patch as installer

class Roundtrip(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        game, pkg = Path(temp.name)/'game', Path(temp.name)/'pkg'
        self.game, self.pkg = game,pkg
        self.plugin = game/installer.PLUGIN
        hashes={}
        for name in [installer.PLUGIN,*installer.ACTORS]:
            for root in (game,pkg):
                (root/name).parent.mkdir(parents=True,exist_ok=True)
            (pkg/name).write_bytes(b'update')
            hashes[name]=installer.digest(pkg/name)
        (pkg/'payload.json').write_text(json.dumps(hashes))
        self.plugin.write_bytes(b'initial')
        self.enterContext(patch.multiple(installer, BASE={}, OLD=installer.digest(self.plugin)))

    def test_roundtrip(self):
        installer.apply(self.game,self.pkg,actors=True)
        self.assertEqual(self.plugin.read_bytes(),b'update')
        installer.apply(self.game,self.pkg,undo=True)
        self.assertEqual(self.plugin.read_bytes(),b'initial')
        self.assertFalse(any((self.game/n).exists() for n in installer.ACTORS))

    def test_protect_user_changes(self):
        installer.apply(self.game,self.pkg)
        self.plugin.write_bytes(b'user')
        with self.assertRaises(ValueError):
            installer.apply(self.game,self.pkg,undo=True)
        self.assertEqual(self.plugin.read_bytes(),b'user')

    def test_updated_game_missing_plugin(self):
        installer.apply(self.game,self.pkg,actors=True)
        self.plugin.unlink()
        with patch.object(installer,'BASE',{'system/XIII.exe':'updated'}):
            installer.apply(self.game,self.pkg,undo=True)
        self.assertEqual(self.plugin.read_bytes(),b'initial')

    def test_missing_executable_rejected(self):
        with patch.object(installer,'BASE',{'system/XIII.exe':'unknown'}):
            with self.assertRaises(ValueError):
                installer.apply(self.game,self.pkg)
        self.assertEqual(self.plugin.read_bytes(),b'initial')

    def test_partial_install(self):
        old=installer.replace
        def fail(src,dest):
            if dest.name==Path(installer.ACTORS[2]).name:
                raise OSError('disk error')
            old(src,dest)
        with patch.object(installer,'replace',fail),self.assertRaises(OSError):
            installer.apply(self.game,self.pkg,actors=True)
        self.assertEqual(self.plugin.read_bytes(),b'initial')
        self.assertFalse(any((self.game/n).exists() for n in installer.ACTORS))

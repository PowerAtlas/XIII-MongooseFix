import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class VersionTest(unittest.TestCase):
    def test_commits_and_merges(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            src = Path(__file__).resolve().parents[1]
            for name in ('.githooks', 'tools'):
                (root / name).mkdir()
            for name in ('.gitattributes', '.githooks/pre-commit',
                         '.githooks/pre-merge-commit', 'tools/version.py'):
                shutil.copy(src / name, root / name)
            env = {k:v for k,v in os.environ.items() if not k.startswith('GIT_')}

            def run(*args):
                return subprocess.check_output(args, cwd=root, env=env, text=True).strip()

            def git(*args):
                return run('git', *args)

            def commit():
                git('commit','-qm','test')

            version = root/'VERSION'
            git('init','-q','-b','main')
            git('config','user.name','test')
            git('config','user.email','test@example.org')
            git('config','commit.gpgsign','false')
            run('python3','tools/version.py','--install')
            version.write_text('2.3.0\n')
            git('add','.')
            commit()
            git('switch','-qc','other')
            (root/'a').write_text('staged')
            git('add','a')
            (root/'a').write_text('local only')
            run('python3','tools/version.py')
            commit()
            self.assertEqual(git('show','HEAD:a'),'staged')
            self.assertEqual(git('show','HEAD:VERSION'),'2.3.1')
            git('add','a')
            commit()
            git('switch','-q','main')
            (root/'b').touch()
            git('add','b')
            commit()
            with self.assertRaises(subprocess.CalledProcessError):
                git('merge','--no-edit','other')
            commit()
            self.assertEqual(git('show','HEAD:VERSION'),'2.3.3')
            version.write_text('2.4.0\n')
            git('add','VERSION')
            commit()
            git('switch','-q','other')
            (root/'c').touch()
            git('add','c')
            commit()
            git('merge','--no-commit','--no-edit','main')
            commit()
            self.assertEqual(git('show','HEAD:VERSION'),'2.4.1')

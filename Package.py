import os, pathlib, shutil, subprocess, sys

Root = pathlib.Path(__file__).resolve().parent
Sdk = pathlib.Path(os.environ.get('IRXME_SDK', Root.parent / 'ps2-irx-me')).resolve()
Name, Title = 'gameinfo', 'Game Info IRX'
Plugins = [Root / 'gameinfo']
Files = {'LICENSE': 'LICENSE.txt'}
Build, Package = Root / 'build', Root / 'build/package' / Title

shutil.rmtree(Build / 'package', ignore_errors=True)
shutil.copytree(Root / 'package', Package)
(Package / 'irxme/p3fes').mkdir(parents=True, exist_ok=True)
for Plugin in Plugins:
    subprocess.run([Sdk / 'irxme', 'plugin', Plugin, '--game', 'p3fes', '--out', Build], check=True)
    shutil.copy(Build / f'{Plugin.name}.irx', Package / 'irxme/p3fes')
for File, Place in Files.items():
    (Package / Place).parent.mkdir(parents=True, exist_ok=True)
    (shutil.copytree if (Root / File).is_dir() else shutil.copy)(Root / File, Package / Place)
subprocess.run([sys.executable, '-m', 'zipfile', '-c', f'{Name}.zip', f'{Title}/'], cwd=Build / 'package', check=True)
print(Build / 'package' / f'{Name}.zip')

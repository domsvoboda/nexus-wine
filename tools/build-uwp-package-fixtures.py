#!/usr/bin/env python3
"""Build account-free package API regressions against a configured x64 Wine tree."""
# SPDX-License-Identifier: LGPL-2.1-or-later
import argparse
from pathlib import Path
import shutil
import subprocess
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('build', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
repo = Path(__file__).resolve().parents[1]
build, output = args.build.resolve(), args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
compiler = ['x86_64-w64-mingw32-gcc', '-D__WINESRC__',
            '-I' + str(build / 'include'), '-I' + str(repo / 'include')]
libs = [str(build / 'dlls/combase/x86_64-windows/libcombase.a'), '-lole32', '-luuid']
template = (repo / 'dlls/windows.ui.xaml/tests/uwp/lifecycle-manifest.xml').read_text()

for module, test, name in [
    ('windows.storage', 'file', 'storage-file'),
    ('windows.storage.applicationdata', 'roaming', 'roaming'),
    ('windows.applicationmodel.resources.core', 'manager', 'manager'),
    ('twinapi.appcore', 'memory_manager', 'memory'),
    ('windows.ui', 'dispatcher', 'dispatcher'),
]:
    target = output / name
    target.mkdir(exist_ok=True)
    include_dir = build / 'dlls' / module / 'tests'
    include_dir.mkdir(parents=True, exist_ok=True)
    exe = name + '-test.exe'
    subprocess.run(compiler + ['-DSTANDALONE', '-I' + str(include_dir),
                   str(repo / 'dlls' / module / 'tests' / (test + '.c'))] + libs +
                   ['-o', str(target / exe)], check=True)
    # Package identity is inferred from the executable's adjacent manifest.
    root = ET.fromstring(template)
    ns = {'p': 'http://schemas.microsoft.com/appx/manifest/foundation/windows10'}
    identity = root.find('p:Identity', ns)
    identity.set('Name', 'NexusWine.PackageFixture.' + name)
    app = root.find('p:Applications/p:Application', ns)
    app.set('Executable', exe)
    app.set('EntryPoint', 'NexusWine.PackageFixture.' + name)
    ET.ElementTree(root).write(target / 'AppxManifest.xml', encoding='utf-8', xml_declaration=True)
    if test == 'manager':
        shutil.copyfile(repo / 'dlls' / module / 'tests/manager.pri', target / 'resources.pri')

module = repo / 'dlls/windows.security.authentication.web.core'
subprocess.run(compiler + [str(module / 'context.c'), str(module / 'tests/context.c')] + libs +
               ['-o', str(output / 'auth-context-test.exe')], check=True)
print('Fixtures built in', output)

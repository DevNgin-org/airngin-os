"""Check repository structure before sending a source archive to a reviewer."""
from pathlib import Path
import ast, re, sys
root = Path(__file__).resolve().parents[1]
errors = []
version = (root/'VERSION').read_text().strip()
header = (root/'components/airngin/include/airngin.h').read_text()
if f'#define AIRNGIN_VERSION "{version}"' not in header:
    errors.append('VERSION differs from AIRNGIN_VERSION')
for p in root.rglob('*'):
    if not p.is_file() or '.git' in p.parts:
        continue
    if p.name in ('secrets.h','.env') or p.suffix in ('.bin','.pem','.key','.vsix','.elf','.pyc') or 'build' in p.relative_to(root).parts:
        errors.append(str(p.relative_to(root)))
    if p.suffix=='.py':
        ast.parse(p.read_text(), filename=str(p))
    if p.suffix=='.md':
        for link in re.findall(r'\]\(([^)# ]+)',p.read_text()):
            if '://' not in link and not (p.parent/link).exists():
                errors.append(f'{p.name} links to missing {link}')
if errors:
    sys.exit('Review these files before release: '+str(errors[:15]))
print('PASS source layout, links, Python syntax and version '+version)

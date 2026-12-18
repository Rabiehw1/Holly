"""Offline checks for the production boundary. Run with Python and PyYAML."""
from pathlib import Path
import yaml

workflow = yaml.safe_load((Path(__file__).parents[1] / '.github/workflows/holly-release.yml').read_text())
jobs = workflow['jobs']
assert workflow['permissions'] == {'contents': 'read'}
assert {name for name, job in jobs.items() if job.get('permissions', {}).get('contents') == 'write'} == {'tag', 'publish'}
for name in ('tag', 'publish'):
    assert jobs[name]['if'] == "github.ref == 'refs/heads/master'"
for name in ('windows', 'bootrom'):
    assert "needs.tag.result == 'skipped' && github.ref != 'refs/heads/master'" in jobs[name]['if']
    assert any(s.get('uses', '').startswith('actions/upload-artifact@') for s in jobs[name]['steps'])
for job in jobs.values():
    refs = [s['with']['ref'] for s in job['steps'] if s.get('uses', '').startswith('actions/checkout@')]
    assert refs == ['${{ github.sha }}']

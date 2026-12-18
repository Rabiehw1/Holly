"""Linux standalone session regression. Uses only disposable files."""
import json
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work/'version.h').write_text('#define GIT_VERSION "test"\n#define GIT_HASH "test"\n')
    (work/'driver.cpp').write_text(r'''
#include "Session.cpp"
#include <cassert>
#include <csignal>
#include <sys/resource.h>
int main(int argc, char **argv) {
    session::parseArgs(argc, argv);
    session::start(".");
    if (argc == 4) {
        signal(SIGXFSZ, SIG_IGN);
        rlimit limit{1,1};
        assert(setrlimit(RLIMIT_FSIZE, &limit) == 0);
        session::setGame("must not replace");
    } else {
        for (int i=0; i<2000; ++i)
            session::setGame(std::to_string(i));
        session::finish();
        assert(!session::replaceFile(argv[2], "cannot replace a directory"));
    }
}
''')
    subprocess.run(['c++', '-std=c++17', '-pthread', '-I', work, '-I', root/'core/log',
                    '-I', root/'core/deps/nowide/include', work/'driver.cpp', '-o', work/'run'], check=True)
    logs = work/'José 日本'
    logs.mkdir()
    status = logs/'last-session.json'
    status.write_text('{"state":"old"}')
    cmd = [work/'run', '-logs_path', logs]
    with subprocess.Popen(cmd) as process:
        reads = 0
        while process.poll() is None:
            assert json.loads(status.read_bytes())['state'] in ('old', 'running', 'exited')
            reads += 1
        assert reads and process.returncode == 0
    assert json.loads((logs/'last-session.prev.json').read_bytes())['state'] == 'old'
    assert json.loads(status.read_bytes())['state'] == 'exited'
    subprocess.run(cmd + ['short-write'], check=True)
    assert json.loads(status.read_bytes())['game'] == ''
    assert json.loads((logs/'last-session.prev.json').read_bytes())['state'] == 'exited'
    assert not list(work.rglob('*.tmp'))

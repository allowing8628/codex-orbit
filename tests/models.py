import json
import sqlite3
import subprocess
from pathlib import Path

D = Path(__file__).resolve().parents[1] / "build"
F = D / "fixture"
F.mkdir(exist_ok=True)
A = "00000000-0000-0000-0000-000000000001"
B = "00000000-0000-0000-0000-000000000002"
g = sqlite3.connect(F / ".codex-global-state.sqlite")
t = sqlite3.connect(F / "state_5.sqlite")
g.execute("create table if not exists settings (key text primary key,value text)")
t.execute("create table if not exists threads (id text primary key, model text)")
proc = subprocess.Popen(
    [D / "Orbit.exe", "/fixtureloop"],
    stdin=subprocess.PIPE,
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    cwd=D,
    creationflags=subprocess.CREATE_NO_WINDOW,
)


def write(data):
    for k, v in data.items():
        g.execute("replace into settings values(?,?)", (k, json.dumps(v)))
    g.commit()


def route(uid):
    write({"desktop-last-route-v1": {"route": "/local/" + uid if uid else "/"}})


def pick(model):
    write({"composer-recent-model-configurations-v1": [{"model": model}]})


def thread(uid, model):
    t.execute("replace into threads values(?,?)", (uid, model))
    t.commit()


def pref(name):
    (F / "config.toml").write_text(
        f'model = "{name}"\n[other]\nmodel="gpt-6-luna"\n', encoding="utf8"
    )


def test(what, target):
    proc.stdin.write(b"x")
    proc.stdin.flush()
    got = proc.stdout.readline().decode().strip()
    print(what, got)
    assert int(got) == target, what


try:
    pref("gpt-6.3-astra")
    route(A)
    pick("gpt-6.3-astra")
    thread(A, "gpt-6.3-astra")
    test("Start in Astra", 0)
    thread(B, "gpt-6.1-terra")
    test("Ignore background thread", 0)
    route(B)
    test("Foreground thread changed", 3)
    pick("gpt-6.2-sol")
    test("Ignore unrelated global recents", 3)
    pref("gpt-6.2-sol")
    test("Default updated before prompt", 1)
    pref("gpt-6.2-sol")
    thread(B, "gpt-6.2-sol")
    test("After request", 1)
    route(A)
    test("Return to Astra", 0)
    pref("gpt-6-luna")
    test("Default changed", 2)
    thread(A, "gpt-6-luna")
    test("Luna confirmed", 2)
    route("")
    test("New chat", 2)
    pick("gpt-6.1-terra")
    test("New chat before first send", 3)
    for name, i in [
        ("gpt-6.2-astra", 0),
        ("gpt-6.1-sol", 1),
        ("gpt-6.3-astra", 0),
        ("gpt-6.1-terra", 3),
        ("gpt-6-lunna", 2),
        ("gpt-5.6-terra", 3),
        ("gpt-5.6-luna", 2),
    ]:
        pref(name)
        test(name, i)
    route(A)
    thread(A, "gpt-6.2-sol")
    test("Thread prior to default", 1)
    route(B)
    thread(B, "gpt-6.1-terra")
    test("Return to Terra", 3)
finally:
    proc.stdin.close()
    status = proc.wait(timeout=5)
    g.close()
    t.close()
    assert status == 0, status

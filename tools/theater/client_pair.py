"""Scratch-only graphical Halo 2 Forever clients for the Linux ONLINE checks.

Each process owns a real SDL window and private X server. A private session
bus, keyring and SQLite test database supply remembered test identities. No
provider browser, external login, or host desktop settings are needed.
"""
import contextlib
from concurrent.futures import ThreadPoolExecutor
import ctypes
import ctypes.util
import hashlib
import os
from pathlib import Path
import re
import secrets
import select
import subprocess
import sys
import time
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
from native_split_screen_menu_startup import X11Input


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def wait_for(predicate, description, timeout, clients):
    deadline = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() > deadline:
            raise TimeoutError(description)
        if any(c.process.poll() is not None for c in clients):
            raise RuntimeError("A client stopped during " + description)
        time.sleep(.1)
    print("Observed", description, flush=True)


def both(clients, action):
    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(action, clients))


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def private_bus(stack, work, env):
    # Keep the sockets close to the scratch root for sockaddr_un's path limit.
    directory = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve()
    ctl = directory / ("g" + secrets.token_hex(3))
    ctl.mkdir(mode=0o700)
    address = "unix:path=" + str(ctl / "bus")
    log = stack.enter_context((work / "bus.log").open("wb"))
    bus = subprocess.Popen(["dbus-daemon", "--session", "--nofork", "--address=" + address,
                            "--print-address=1"], env=env, stdout=subprocess.PIPE, stderr=log)
    stack.callback(stop, bus)
    if not select.select([bus.stdout], [], [], 10)[0]:
        raise RuntimeError("Private session bus startup timed out")
    actual = bus.stdout.readline().decode().strip()
    if not actual.startswith(address + ","):
        raise RuntimeError("Private session bus was not bound to the test directory")
    env.update(DBUS_SESSION_BUS_ADDRESS=actual, GNOME_KEYRING_CONTROL=str(ctl))
    daemon = subprocess.Popen(["gnome-keyring-daemon", "--foreground", "--components=secrets",
                               "--unlock", "--control-directory", str(ctl)],
                              env=env, stdin=subprocess.PIPE, stdout=log, stderr=log)
    stack.callback(stop, daemon)
    daemon.stdin.write(secrets.token_hex().encode())
    daemon.stdin.close()
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline and daemon.poll() is None:
        owner = subprocess.run(["dbus-send", "--session", "--dest=org.freedesktop.DBus",
                                "--print-reply", "/org/freedesktop/DBus",
                                "org.freedesktop.DBus.NameHasOwner", "string:org.freedesktop.secrets"],
                               env=env, capture_output=True, timeout=3)
        if b"boolean true" in owner.stdout:
            return
        time.sleep(.1)
    raise RuntimeError("Scratch keyring did not acquire the private bus")


def private_display(stack, root, env):
    # Xvfb chooses a free number and atomically reserves its own display.
    auth = root / "xauth"
    auth.touch(mode=0o600)
    cookie = secrets.token_hex(16)
    def allow(display):
        subprocess.run(["xauth", "-f", str(auth), "source", "-"],
                       input=f"add {display} . {cookie}\n".encode(), env=env, check=True)
    allow(":0")
    read_fd, write_fd = os.pipe()
    with os.fdopen(read_fd, "rb") as reader:
        log = stack.enter_context((root / "xvfb.log").open("wb"))
        with os.fdopen(write_fd, "wb"):
            display = subprocess.Popen(
                ["Xvfb", "-displayfd", str(write_fd), "-auth", str(auth), "-nolisten", "tcp",
                 "-noreset", "-screen", "0", "800x600x24"],
                env=env, pass_fds=(write_fd,), stdout=log, stderr=log)
            stack.callback(stop, display)
        if not select.select([reader], [], [], 12)[0]:
            raise RuntimeError("Private X server did not start")
        number = reader.readline().decode().strip()
    if not number.isdecimal():
        raise RuntimeError("Private X server did not publish a display")
    allow(":" + number)
    env.update(DISPLAY=":" + number, XAUTHORITY=str(auth))


def login(db, env, endpoint, name, subject):
    # Mirrors the production profile namespace and the Steam refresh fixture
    # in the matchmaking service. Only a random, test-owned identity is stored.
    cfg = Path(env["XDG_DATA_HOME"]) / "Halo2Native/Halo2/menu.cfg"
    cfg.parent.mkdir(parents=True)
    key = secrets.token_hex(16)
    cfg.write_text(f'halo2-native-menu-v1\nactive "{name}"\nprofile "{name}"\nlogin_key "{name}" "{key}"\n')
    digest = hashlib.sha256()
    for value in (endpoint, str(cfg), key):
        data = value.encode()
        digest.update(len(data).to_bytes(8, "big"))
        digest.update(data)
    refresh = ("h2r_" + secrets.token_urlsafe(32)).encode()
    with db:
        db.execute("INSERT INTO steam_login_refresh VALUES(?,?,?,?)",
                   (hashlib.sha256(refresh).hexdigest(), subject, name, int(time.time()) + 3600))
    subprocess.run(["secret-tool", "store", "--label=Theater test account",
                    "service", "Halo2Forever.Steam.Refresh.v1", "username", digest.hexdigest()],
                   env=env, input=refresh, timeout=10, check=True)


@contextlib.contextmanager
def credentials(db, endpoint, work, names=("Film Host", "Film Guest")):
    base = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve()
    work = Path(work).resolve()
    database = Path(db.execute("PRAGMA database_list").fetchone()[2]).resolve()
    if not work.is_relative_to(base) or not database.is_relative_to(base):
        raise ValueError("Client directories and server state must belong to this test")
    if not re.fullmatch(r"http://127\.0\.0\.1:[1-9][0-9]{0,4}", endpoint):
        raise ValueError("Theater clients require a private loopback HTTP service")
    xlib = ctypes.CDLL(ctypes.util.find_library("X11"))
    if not xlib.XInitThreads():
        raise RuntimeError("Cannot drive two displays concurrently")
    with contextlib.ExitStack() as stack:
        clients = []
        for i, name in enumerate(names):
            if not re.fullmatch(r"[A-Za-z0-9 ]{1,15}", name):
                raise ValueError("Invalid test profile name")
            root = work / f"client-{i}"
            root.mkdir(mode=0o700, parents=True)
            (root / "run").mkdir(mode=0o700)
            config = root / "eos-disabled.env"
            config.write_text("H2_EOS_ENABLED=0\nH2_EOS_PROFILES=0\n")
            config.chmod(0o600)
            env = dict(PATH=os.environ["PATH"], LANG="C.UTF-8", HOME=str(root),
                       XDG_RUNTIME_DIR=str(root / "run"), XDG_DATA_HOME=str(root / "data"),
                       XDG_CACHE_HOME=str(root / "cache"), XDG_CONFIG_HOME=str(root / "config"),
                       HALO2_TEST_SCRATCH=str(root), TMPDIR=str(root), TMP=str(root), TEMP=str(root),
                       H2_THEATER_DIAGNOSTICS="1", H2_EOS_CONFIG=str(config),
                       H2_EOS_ENABLED="0", H2_EOS_PROFILES="0", H2_EOS_DIAGNOSTICS="1",
                       H2_EOS_CACHE_DIR=str(root / "eos"), H2_ONLINE_TRANSPORT="direct",
                       H2_ACCOUNT_URL=endpoint, H2_MATCHMAKING_URL=endpoint, H2_MASTER_URLS=endpoint,
                       H2_ACCOUNT_ALLOW_LOOPBACK_HTTP="1", H2_MATCHMAKING_ALLOW_LOOPBACK_HTTP="1",
                       H2_DIRECTORY_ALLOW_LOOPBACK_HTTP="1", H2_MASTER_ALLOW_LOOPBACK_HTTP="1",
                       H2_NET_PROFILE="unlimited", SDL_VIDEODRIVER="x11", SDL_AUDIODRIVER="dummy",
                       VK_DRIVER_FILES="/usr/share/vulkan/icd.d/lvp_icd.json", LP_NUM_THREADS="4")
            private_bus(stack, root, env)
            login(db, env, endpoint, name, str(76561197960287930 + i))
            private_display(stack, root, env)
            clients.append(env)
        yield clients


class Client:
    def __init__(self, exe, maps, env):
        self.root = Path(env["HALO2_TEST_SCRATCH"])
        self.log = self.root / "runtime.log"
        self.env = env.copy()
        exe = Path(exe).resolve()
        self.env.setdefault("H2_SECURITY_LIBRARY", str(exe.parent / "online-protocol/Release/libhalo2_online_security_ffi.so"))
        self.command = ["stdbuf", "-oL", "-eL", str(exe), "--menu", "--menu-maps",
                        str(Path(maps).resolve()), "--skip-intro", "--viewport", "640", "480", "--mute"]
        self.process = self.keyboard = None

    def __enter__(self):
        with patch.dict(os.environ, {k: self.env[k] for k in ("DISPLAY", "XAUTHORITY")}):
            self.keyboard = X11Input()
        with self.log.open("wb") as log:
            self.process = subprocess.Popen(self.command, env=self.env, cwd=ROOT, stdout=log, stderr=log)
        return self

    def __exit__(self, *args):
        self.close()

    def trace(self):
        return self.log.read_text(errors="replace")

    def wait(self, substring, timeout=160, start=0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if substring in self.trace()[start:]:
                return
            if self.process.poll() is not None:
                raise RuntimeError(f"{self.root.name} exited with {self.process.returncode} before {substring}")
            time.sleep(.08)
        raise TimeoutError(f"Timed out waiting for {self.root.name} to report {substring}")

    def key(self, name, delay=.25):
        if self.process.poll() is not None:
            raise RuntimeError("Client closed before key " + name)
        # Starting or ending gameplay can replace the SDL window.
        self.keyboard.window = None
        self.keyboard.key(name)
        time.sleep(max(0, delay - .19))

    def keys(self, *names):
        for name in names:
            self.key(name)

    def shot(self, name):
        path = self.root / (name + ".png")
        subprocess.run(["import", "-window", "root", str(path)], env=self.env, check=True, timeout=8)
        return path

    def close(self):
        if self.process is not None and self.process.poll() is None:
            try:
                self.keyboard.window = None
                self.keyboard.focus()
                self.keyboard.close_window()
                self.process.wait(timeout=18)
            except (subprocess.TimeoutExpired, RuntimeError):
                stop(self.process)
        if self.keyboard:
            self.keyboard.close()
            self.keyboard = None


def go_online(client, timeout=180):
    """Use the existing profile, then let the native login restore its grant."""
    client.wait("Menu ready screen=9", timeout)
    client.key("Return")
    client.wait("Menu screen 10", 12)
    client.key("Return")
    client.wait("Menu screen 6", 12)
    client.keys("Down", "Return")
    client.wait("Menu screen 218", 12)
    client.keys("Down", "Return")
    client.wait("Menu screen 186", 35)


def menu(client, key, destination, timeout=15):
    """Wait for a new selected row or menu transition after one input."""
    offset = len(client.trace())
    client.key(key)
    client.wait(destination, timeout, offset)


def theater(client):
    menu(client, "Escape", "Menu screen 218")
    menu(client, "Escape", "Menu screen 6")
    client.keys("Down", "Down")
    menu(client, "Down", "label=THEATER MODE")
    menu(client, "Return", "label=All Films")


def friends(clients, db):
    """Open the Theater library as two signed-in friends without a party."""
    both(clients, go_online)
    players = db.execute("SELECT player FROM player_identities WHERE provider='steam' "
                         "ORDER BY subject").fetchall()
    if len(players) != 2 or db.execute("SELECT count(*) FROM party_members").fetchone()[0]:
        raise RuntimeError("Expected two signed-in players without a party")
    with db:
        db.execute("INSERT INTO player_friendships VALUES(min(?1,?2),max(?1,?2),?1,1)",
                   (players[0][0], players[1][0]))
    both(clients, theater)
    return players

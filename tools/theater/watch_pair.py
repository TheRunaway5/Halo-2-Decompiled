#!/usr/bin/env python3
"""Watch Party UI acceptance test. Run under tools/run_test.py on Linux.

Pass --fixture theater_film_tests for a neutral Armory film, or --reader
theater_runtime_tests to first play an ONLINE match and screen its host film.
The participants have private remembered sign-ins and an existing friendship.
All party creation, invitations, transfers and controls go through the game.
"""

import argparse
from contextlib import closing
import hashlib
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import time

from client_pair import Client, ROOT, credentials, digest, friends, menu, wait_for

sys.path.insert(0, str(ROOT / "tools"))
from test_rust_matchmaking_service import Server


def screening(clients, db):
    host, guest = clients
    players = friends(clients, db)
    guest.keys(*(["Down"] * 8))
    guest.wait("label=Watch Party", 8)
    menu(guest, "Return", "label=Join Screening")

    menu(host, "Return", "Theater menu screen=206")
    menu(host, "Return", "label=Start Film")
    menu(host, "Down", "label=Save Film")
    menu(host, "Down", "label=Host Watch Party")
    menu(host, "Return", "label=Cancel")
    menu(host, "Up", "label=Host")
    menu(host, "Return", "Theater service host ready", 40)
    host.wait("Theater menu screen=206 selected=0 label=Start Film", 10,
              host.trace().index("Theater service host ready"))
    records = db.execute("SELECT size FROM theater_files WHERE party IS NOT NULL "
                         "AND size=received AND owner=?", players[0]).fetchall()
    if len(records) != 1:
        raise RuntimeError("No completed private screening upload")
    print("Host created a private screening of", records[0][0], "bytes", flush=True)

    menu(host, "Down", "label=Invite Friend")
    menu(host, "Return", "label=Film Guest")
    menu(host, "Return", "label=Invite Friend")
    wait_for(lambda: db.execute("SELECT 1 FROM party_invites WHERE inviter=? AND target=?",
                                (players[0][0], players[1][0])).fetchone(),
             "invitation sent by the screening host", 15, clients)

    def accepted():
        if db.execute("SELECT 1 FROM party_members GROUP BY party HAVING count(*)=2").fetchone():
            return True
        # The native account API polls asynchronously for new invitations.
        guest.key("F9", delay=1)
        return False

    wait_for(accepted, "guest joined from the in-game notification", 30, clients)
    menu(guest, "Return", "Theater service join ready", 40)
    wait_for(lambda: db.execute("SELECT count(*) FROM theater_viewers").fetchone()[0] == 2,
             "two screening viewers", 15, clients)
    download, = (guest.root / "theater").glob(".transfer-*/transfer")
    staged, = download.parent.glob("*.h2film")
    stored = hashlib.sha256()
    for (block,) in db.execute("SELECT body FROM theater_blocks ORDER BY offset"):
        stored.update(block)
    # The viewer re-encodes its playback copy with a fresh creation timestamp.
    if (not staged.is_file() or download.stat().st_size != records[0][0]
            or digest(download) != stored.hexdigest()):
        raise RuntimeError("Viewer's private download does not match the uploaded blocks")
    print("Private transfer sha256", stored.hexdigest(), flush=True)
    menu(host, "Up", "label=Start Film")
    menu(host, "Return", "Theater service start requested")
    return download.parent


def sample(client, start=0):
    log = client.trace()[start:]
    offset = log.rfind("Theater party role=")
    if offset < 0:
        return {}
    return dict(re.findall(r"(\w+)=([\w.]+)", log[offset:].splitlines()[0]))


def playback(clients, db, screen_client):
    host, guest = clients

    def playing(client, role, minimum):
        frame = sample(client)
        return (frame.get("role") == role and frame.get("paused") == "0" and
                frame.get("seeking") == "0" and int(frame["tick"]) >= minimum)

    def paused(camera, tick=None, start=(0, 0)):
        def synchronized():
            a, b = (sample(c, pos) for c, pos in zip(clients, start))
            clock = db.execute("SELECT tick FROM theater_files WHERE playing=1 AND rate=0").fetchone()
            if not clock or (tick is not None and tick != clock[0]):
                return False
            return all(frame.get("role") == role and frame.get("camera") == mode and
                       frame.get("paused") == "1" and frame.get("seeking") == "0" and
                       frame.get("tick") == str(clock[0]) == frame.get("remote_tick") and
                       frame.get("remote_rate") == "0"
                       for frame, role, mode in ((a, "host", "0"), (b, "viewer", camera)))

        wait_for(synchronized, "both clients paused at the host clock", 150, clients)
        print("Paused ticks", sample(host)["tick"], sample(guest)["tick"],
              "camera modes", sample(host)["camera"], sample(guest)["camera"], flush=True)
        return int(sample(host)["tick"])

    wait_for(lambda: playing(host, "host", 5), "host film advancing", 300, clients)
    host.key("space")
    guest.wait("Theater party role=viewer", 300)
    tick = paused("0")
    guest.keys("c", "space", "Right", "F5")
    paused("3", tick, tuple(len(c.trace()) for c in clients))
    host.key("period")
    paused("3", tick + 1)
    host.key("space")
    wait_for(lambda: playing(host, "host", tick + 5) and playing(guest, "viewer", tick + 5),
             "host and guest advancing after resume", 45, clients)
    host.key("Down")
    wait_for(lambda: sample(guest).get("remote_rate") == "0.5" and
             db.execute("SELECT 1 FROM theater_files WHERE playing=1 AND rate=500").fetchone(),
             "guest received the host's half-speed clock", 15, clients)
    host.key("space")
    current = paused("3")
    if current <= tick + 1:
        raise RuntimeError("Clock did not advance")
    if current < 300:
        offsets = tuple(len(c.trace()) for c in clients)
        started = time.monotonic()
        host.key("Left")
        paused("3", 0, offsets)
        print("Host rewind to both clocks paused at zero", round(time.monotonic() - started, 3),
              "seconds", flush=True)
    if screen_client:
        # A joining player records recipient snapshots. Exercise a different
        # subject on the viewer and compare a first skip with a cached skip.
        subject = sample(host)["subject"]
        guest.key("bracketright")
        wait_for(lambda: sample(guest).get("camera") == "1" and
                 sample(guest).get("subject", subject) != subject and sample(host).get("subject") == subject,
                 "guest followed the other player independently", 20, clients)
        guest.key("c")
        for key, tick, description in (("Right", 300, "Cold"), ("Left", 0, "Rewind"),
                                       ("Right", 300, "Cached")):
            offsets = tuple(len(c.trace()) for c in clients)
            started = time.monotonic()
            host.key(key)
            paused("3", tick, offsets)
            print(description, "seek to", tick, "both clocks paused after",
                  round(time.monotonic() - started, 3), "seconds", flush=True)
            if description == "Cold":
                wait_for(lambda: all("Theater multiplayer checkpoint command=300 " in c.trace() for c in clients),
                         "both clients captured the ten-second checkpoint", 20, clients)
            elif description == "Cached":
                wait_for(lambda: all("Theater multiplayer restored command=300 " in c.trace()[pos:]
                                     for c, pos in zip(clients, offsets)),
                         "both clients restored the ten-second checkpoint", 20, clients)


def drive(clients, db, film, host_first, screen_client):
    host, guest = clients
    if host.process.pid == guest.process.pid or list(guest.root.rglob("*.h2film")):
        raise RuntimeError("Expected distinct game processes and an empty guest library")
    original = digest(film)
    print("Client PIDs", host.process.pid, guest.process.pid, "film sha256", original, flush=True)
    transfer = screening(clients, db)
    playback(clients, db, screen_client)
    offsets = tuple(len(client.trace()) for client in clients)
    if not host_first:
        guest.keys("Escape", "Return")
        wait_for(lambda: not transfer.exists() and
                 db.execute("SELECT count(*) FROM theater_viewers").fetchone()[0] == 1,
                 "guest ejected and its private transfer removed", 90, clients)
    host.keys("Escape", "Return")
    wait_for(lambda: not db.execute("SELECT 1 FROM theater_files UNION ALL "
                                    "SELECT 1 FROM theater_blocks").fetchone(),
             "host ejected and server removed the private film and blocks", 90, clients)
    if host_first:
        wait_for(lambda: not transfer.exists(),
                 "guest automatically dropped the private film after the host left", 5, clients)
    wait_for(lambda: all("Theater menu screen=206" in c.trace()[pos:]
                         for c, pos in zip(clients, offsets)),
             "both clients returned to Theater", 180, clients)
    if any(guest.root.rglob("*.h2film")) or digest(film) != original:
        raise RuntimeError("Screening changed the library or left a copy behind")


def run(args):
    base = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    work = base / "watch"
    work.mkdir(mode=0o700)
    print("Owned scratch", base, flush=True)
    if args.reader:
        import online_pair
        source = online_pair.run(args)["client" if args.screen_client else "host"]
    for path in (args.game, args.server, args.fixture or args.reader):
        print(path.name, digest(path), flush=True)
    state = work / "state"
    with closing(Server(args.server, state, work)) as server:
        endpoint = f"http://{server.host}:{server.port}"
        with closing(sqlite3.connect(state / "registry.sqlite3")) as db, credentials(db, endpoint, work) as env:
            recent = Path(env[0]["HALO2_TEST_SCRATCH"]) / "theater/recent"
            if args.reader:
                recent.mkdir(parents=True)
                shutil.copyfile(source, recent / source.name)
            else:
                subprocess.run([args.fixture, "--watch-fixture"], env=env[0], check=True, timeout=30)
            film, = recent.glob("*.h2film")
            with Client(args.game, args.maps, env[0]) as host, Client(args.game, args.maps, env[1]) as guest:
                try:
                    drive((host, guest), db, film, host_first=bool(args.reader), screen_client=args.screen_client)
                finally:
                    for client in (host, guest):
                        print(client.root.name, flush=True)
                        for line in client.trace().splitlines():
                            if line.startswith(("Theater menu ", "Theater service ", "Theater campaign checkpoint",
                                                "Theater multiplayer checkpoint", "Theater campaign restored",
                                                "Theater multiplayer restored", "Frontend GPU:")):
                                print(line[:180], flush=True)
                        print("Last party sample", sample(client), flush=True)
            print("Watch client exit codes", host.process.returncode, guest.process.returncode, flush=True)
            if host.process.returncode or guest.process.returncode:
                raise RuntimeError("Watch Party client did not exit cleanly")
            print("PASS two-client Watch Party", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    def path(value):
        return Path(value).resolve(strict=True)
    for name in ("game", "maps", "server"):
        parser.add_argument("--" + name, required=True, type=path)
    film = parser.add_mutually_exclusive_group(required=True)
    film.add_argument("--fixture", type=path)
    film.add_argument("--reader", type=path)
    parser.add_argument("--screen-client", action="store_true",
                        help="record a longer ONLINE match and exercise the joining film's ten-second checkpoint")
    args = parser.parse_args()
    if args.screen_client and not args.reader:
        parser.error("--screen-client requires --reader")
    run(args)

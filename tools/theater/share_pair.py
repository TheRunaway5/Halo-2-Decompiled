#!/usr/bin/env python3
"""Exercise File Share from two Linux Halo 2 Forever windows via tools/run_test.py.

Use --fixture theater_film_tests for the neutral Armory film. Only the private
server's two synthetic friends are present. Each upload, recommendation,
download, refresh and removal uses the regular Theater menu.
"""

import argparse
from contextlib import closing
import hashlib
import os
from pathlib import Path
import sqlite3
import subprocess
import sys

from client_pair import Client, ROOT, credentials, digest, friends, menu, wait_for

sys.path.insert(0, str(ROOT / "tools"))
from test_rust_matchmaking_service import Server


def film_content(data, recent):
    # theater_film.cpp re-encodes the film for each library. Verify the
    # H2FILM01 envelope before excluding its timestamp and automatic flag.
    end = 44 + int.from_bytes(data[8:12], "little")
    header = data[44:end]
    stream = data[end:]
    if (data[:8] != b"H2FILM01" or len(header) < 49 or not stream
            or hashlib.sha256(header).digest() != data[12:44]
            or header[8] != int(recent) or int.from_bytes(header[9:13], "little") != 1800
            or int.from_bytes(header[-36:-32], "little") != len(stream)
            or hashlib.sha256(stream).digest() != header[-32:]):
        raise RuntimeError("Invalid Armory film header, duration or command stream")
    return header[9:], stream


def upload(owner, db, player, original):
    menu(owner, "Return", "Theater menu screen=206")
    menu(owner, "Return", "label=Start Film")
    owner.keys("Down", "Down")
    for label, text in (("Rename", "armory"), ("Edit Description", "sample")):
        menu(owner, "Down", "label=" + label)
        menu(owner, "Return", "Menu screen 167")
        owner.keys(*text)
        menu(owner, "Return", "label=" + label)
    menu(owner, "Down", "label=Upload to File Share")
    menu(owner, "Return", "label=Cancel")
    menu(owner, "Up", "label=Upload")
    menu(owner, "Return", "label=armory", 40)
    (key, size), = db.execute(
        "SELECT id,size FROM theater_files WHERE owner=? AND size=received AND party IS NULL "
        "AND kind='film' AND name='armory' AND description='sample'", (player,))
    data = bytearray()
    for offset, block in db.execute("SELECT offset,body FROM theater_blocks WHERE file=? ORDER BY offset", (key,)):
        if offset != len(data):
            raise RuntimeError("Non-contiguous File Share upload")
        data.extend(block)
    if len(data) != size or film_content(data, False) != original:
        raise RuntimeError("Uploaded film differs from the owner's recording")
    print("Verified upload", size, "bytes, sha256", hashlib.sha256(data).hexdigest(), flush=True)
    return key


def drive(clients, db, source):
    owner, guest = clients
    if owner.process.pid == guest.process.pid or any(guest.root.rglob("*.h2film")):
        raise RuntimeError("Expected two independent clients and an empty recipient library")
    initial = digest(source)
    original = film_content(source.read_bytes(), True)
    print("Client PIDs", owner.process.pid, guest.process.pid, "source sha256", initial, flush=True)
    (sender,), (recipient,) = friends(clients, db)
    key = upload(owner, db, sender, original)
    menu(owner, "Return", "label=Download")
    menu(owner, "Down", "label=Recommend to Friend")
    menu(owner, "Return", "label=Film Guest")
    menu(owner, "Return", "label=Recommend to Friend")
    wait_for(lambda: db.execute("SELECT file,player,sender FROM theater_recommendations").fetchall()
             == [(key, recipient, sender)], "recommendation to the private friend", 15, clients)

    guest.keys(*(["Down"] * 6))
    menu(guest, "Down", "label=File Share")
    menu(guest, "Return", "label=* armory", 30)
    menu(guest, "Return", "label=Download")
    # The recipient must wrap to Download without an owner-only removal row.
    menu(guest, "Down", "label=Recommend to Friend")
    menu(guest, "Down", "label=Download")
    guest.key("Return")
    library = guest.root / "theater"
    wait_for(lambda: any(library.glob("saved-*.h2film.info")) and not any(library.glob(".transfer-*")),
             "recipient download and transfer cleanup", 40, clients)
    saved, = library.rglob("*.h2film")
    if film_content(saved.read_bytes(), False) != original:
        raise RuntimeError("Downloaded gameplay differs from the original recording")
    copied = digest(saved)
    print("Verified download sha256", copied, flush=True)
    menu(guest, "Escape", "label=* armory")

    menu(owner, "Down", "label=Remove from File Share")
    menu(owner, "Return", "label=Cancel")
    menu(owner, "Up", "label=Delete")
    menu(owner, "Return", "label=Refresh", 30)
    if db.execute("SELECT 1 FROM theater_files UNION ALL SELECT 1 FROM theater_blocks "
                  "UNION ALL SELECT 1 FROM theater_recommendations").fetchone():
        raise RuntimeError("Shared file, blocks or recommendation survived owner removal")
    menu(guest, "x", "label=Refresh")
    menu(guest, "Escape", "label=File Share")
    guest.keys("Up", "Up", "Up", "Up")
    menu(guest, "Up", "label=Saved Films")
    menu(guest, "Return", "label=armory")
    menu(guest, "Return", "label=Start Film")
    menu(owner, "Escape", "label=Upload to File Share")
    menu(owner, "Escape", "label=armory")
    menu(owner, "Return", "label=Start Film")
    for client, path, expected in ((owner, source, initial), (guest, saved, copied)):
        if (list(client.root.rglob("*.h2film")) != [path] or digest(path) != expected
                or path.with_suffix(".h2film.info").read_text() != "armory\nsample\n"
                or any((client.root / "theater").glob(".transfer-*"))):
            raise RuntimeError("File Share removal changed a local library or left transfer data")


def run(args):
    base = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    work = base / "share"
    work.mkdir(mode=0o700)
    print("Owned scratch", base, flush=True)
    for path in (args.game, args.server, args.fixture):
        print(path.name, digest(path), flush=True)
    state = work / "state"
    with closing(Server(args.server, state, work)) as server:
        endpoint = f"http://{server.host}:{server.port}"
        with closing(sqlite3.connect(state / "registry.sqlite3")) as db, credentials(db, endpoint, work) as env:
            subprocess.run([args.fixture, "--watch-fixture"], env=env[0], check=True, timeout=30)
            source, = (Path(env[0]["HALO2_TEST_SCRATCH"]) / "theater/recent").glob("*.h2film")
            with Client(args.game, args.maps, env[0]) as owner, Client(args.game, args.maps, env[1]) as guest:
                try:
                    drive((owner, guest), db, source)
                finally:
                    for client in (owner, guest):
                        print(client.root.name, flush=True)
                        for line in client.trace().splitlines():
                            if line.startswith(("Theater menu ", "Theater service ", "Frontend GPU:")):
                                print(line[:180], flush=True)
            codes = owner.process.returncode, guest.process.returncode
            print("Client exit codes", *codes, flush=True)
            if codes != (0, 0):
                raise RuntimeError("File Share clients failed to exit cleanly")
    print("PASS two-client File Share, recommendation, removal and both local libraries", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game", "maps", "server", "fixture"):
        parser.add_argument("--" + name, required=True, type=lambda path: Path(path).resolve(strict=True))
    run(parser.parse_args())

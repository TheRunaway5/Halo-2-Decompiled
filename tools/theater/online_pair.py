#!/usr/bin/env python3
"""Run two graphical Halo 2 Forever clients through private ONLINE matchmaking.

Launch under tools/run_test.py. All provider state, displays, captures, account
grants and films belong to that temporary directory. The test uses the existing
direct UDP transport and a declared Lockout playlist. No public service, EOS
account or pre-recorded match is required.
"""

import argparse
from contextlib import closing
import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import sys
import time

from client_pair import Client, both, credentials, digest, go_online, wait_for

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from test_rust_matchmaking_service import Server


def playlist(work):
    # Only this server's throwaway catalog uses the two-player rule. Retain
    # the same rank configuration as the service's direct room fixture.
    source = ROOT / "multiplayer/master_server/examples/matchmaking-online.json"
    rows = json.loads(source.read_text())["playlists"]
    rank = next(row["rank_configuration"] for row in rows if row["id"] == "team-slayer")
    lockout = dict(id="theater-pair", revision="theater-1", name="Theater Pair",
                   description="Two local clients on Lockout", ranked=False, quickmatch=True,
                   team_size=0, minimum_players=2, maximum_players=2, maximum_party=1,
                   skill=dict(kind="custom", radius=0),
                   stages=[dict(after_seconds=0, rank_numerator=1, rank_denominator=1,
                                minimum_connection=50)],
                   required_compatibility="halo2-native-queue-v12",
                   games=[dict(id="slayer", map="lockout", variant="Slayer", weight=1)],
                   rank_configuration=rank,
                   provenance="Test-only two-player playlist for direct ONLINE recording on Lockout.")
    path = work / "playlist.json"
    path.write_text(json.dumps(dict(version=1, playlists=[lockout])))
    return path


def drive(clients, db, server, long_recording=False):
    both(clients, go_online)
    if len({c.process.pid for c in clients}) != 2:
        raise RuntimeError("Expected two independent game processes")
    print("Two native clients at ONLINE", flush=True)
    both(clients, lambda c: c.key("Return"))  # Quickmatch
    wait_for(lambda: all("Theater menu screen=14 selected=" in c.trace() for c in clients),
             "two pregame lobbies", 30, clients)
    wait_for(lambda: db.execute("SELECT COUNT(DISTINCT party) FROM party_members "
                                "WHERE ready_playlist='theater-pair'").fetchone()[0] == 2,
             "two independent parties ready for Lockout", 50, clients)
    wait_for(lambda: all("Theater menu screen=14 selected=0 label=START GAME" in c.trace()
                         for c in clients), "both lobby leaders able to start", 15, clients)
    both(clients, lambda c: c.key("Return"))  # Start Game
    wait_for(lambda: all("Theater menu screen=210 selected=" in c.trace() for c in clients),
             "two ONLINE searches after the pregame countdown", 50, clients)
    wait_for(lambda: all("ONLINE waiting for matched players to load" in c.trace() for c in clients),
             "both matched worlds loaded", 230, clients)
    wait_for(lambda: all("ONLINE match started with 2 real players" in c.trace() for c in clients),
             "two clients playing the ONLINE match", 200, clients)
    # Allow for cold renderer startup. Exercise the client input channel
    # while both players are present, then flush each world's own film.
    time.sleep(5)
    for c in clients:
        if c.process.poll() is not None:
            raise RuntimeError(f"{c.root.name} exited during gameplay ({c.process.returncode})")
    status, stats = server.request("GET", "/v1/online/status")
    if status != 200 or stats["playing"] != {"users": 2, "guests": 0}:
        raise RuntimeError(f"Expected two ONLINE players, got status={status}, playing={stats.get('playing')}")
    print("Rust service reports 2 players and 0 guests", flush=True)
    both(clients, lambda c: c.keys("space", "w", "w"))
    if long_recording:
        # Software Vulkan can run well below real time. Exercise both input
        # streams and allow time to record past the 300-command checkpoint.
        for step in range(8):
            time.sleep(10)
            both(clients, lambda c: c.keys("a" if step % 2 else "d", "space"))
            print("Recording checkpoint test", step+1, "of 8", flush=True)
    time.sleep(7)
    both(clients, lambda c: c.close())


def compare(clients, reader):
    paths = {}
    for c in clients:
        if c.process.returncode != 0:
            raise RuntimeError(f"{c.root.name} did not exit cleanly ({c.process.returncode})")
        trace = c.trace()
        if not re.search(r"Multiplayer frames=[1-9]\d* ticks=[1-9]\d* ", trace):
            raise RuntimeError("Client did not present gameplay")
        role = re.search(r"Theater recording source=ONLINE role=(host|client)", trace)
        if not role:
            raise RuntimeError("Missing ONLINE recorder admission")
        films = list((c.root / "theater/recent").glob("auto-*.h2film"))
        if len(films) != 1 or "Theater saved " not in trace:
            raise RuntimeError("Missing automatic film from " + role[1])
        paths[role[1]] = films[0]
        print(role[1], "film sha256", digest(films[0]), flush=True)
    if set(paths) != {"host", "client"}:
        raise RuntimeError("Expected one host and one non-host recorder")
    subprocess.run([reader, "--compare-online", paths["host"], paths["client"]],
                   check=True, timeout=60)
    return paths


def observations(client):
    # Never export raw signaling, credentials or private session state.
    labels = ("Menu screen ", "Menu ready ", "Theater menu ", "Theater recording ",
              "Theater saved ", "ONLINE match started ", "ONLINE waiting for ",
              "ONLINE runtime exit reason=", "Multiplayer frames=", "Multiplayer GPU:",
              "Rendered ", "Multiplayer loading: screen=", "Native Slayer: lockout.map ",
              "Theater snapshot recording ", "Could not save recent film:",
              "Native client first presentation ", "Native client preparing ", "Frontend GPU:")
    for line in client.trace().splitlines():
        if line.startswith(labels):
            print(line.split(' to "')[0][:210], flush=True)
        elif "Assertion " in line and "failed." in line:
            print("Native assertion:", line[:500], flush=True)


def run(args):
    """Return verified host and client paths for reuse within this scratch run."""
    work = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    state = work / "state"
    catalog = playlist(work)
    print("Owned scratch", work, flush=True)
    for path in (args.game, args.server, args.reader, catalog):
        print(path.name, digest(path), flush=True)
    server = Server(args.server, state, work, catalog)
    try:
        endpoint = f"http://{server.host}:{server.port}"
        if server.host != "127.0.0.1":
            raise RuntimeError("Expected an isolated loopback listener")
        with closing(sqlite3.connect(state / "registry.sqlite3")) as db:
            with credentials(db, endpoint, work, names=("Film One", "Film Two")) as auth:
                with Client(args.game, args.maps, auth[0]) as a, Client(args.game, args.maps, auth[1]) as b:
                    try:
                        drive((a, b), db, server, getattr(args, "screen_client", False))
                        return compare((a, b), args.reader)
                    finally:
                        for index, client in enumerate((a, b)):
                            print("Client", index + 1, "pid", client.process.pid,
                                  "exit", client.process.poll(), flush=True)
                            observations(client)
    finally:
        server.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game", "maps", "reader", "server"):
        parser.add_argument("--" + name, required=True, type=lambda value: Path(value).resolve(strict=True))
    run(parser.parse_args())

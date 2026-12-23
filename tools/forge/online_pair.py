"""Drive two native games through the private ONLINE Forge playlists.

Run via tools/run_test.py. The service, grants, copies of test variants and
both X servers belong to the disposable test directory.
"""
import argparse
import ctypes
from contextlib import closing
import json
import math
import os
from pathlib import Path
import re
import sqlite3
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/theater"))
sys.path.insert(0, str(ROOT / "tools"))
from client_pair import Client, both, credentials, digest, go_online, wait_for
from test_rust_matchmaking_service import Server


def status(clients, message, timeout=40):
    wait_for(lambda: all(message in c.trace() for c in clients), message, timeout, clients)


def slot(client, base="lockout"):
    return client.root / f"forge/{base}.map.1.h2forge"


def seed(client, count):
    # Both layouts cross a fragment boundary. Keep the blocks separated
    # and above ground so this test doesn't trap a player at a spawn.
    path = slot(client)
    path.parent.mkdir()
    data = dict(format="H2FORGE2", map="lockout.map",
                objects=[dict(piece=0, color=i % 8, position=[2*(i%7)-6, 2*(i//7)-6, 15],
                              rotation=[0, 0, 0], physics=1, id=i+1)
                         for i in range(count)])
    # Drop a Normal block on the center of a Phased support at Z=15.
    data["objects"][0].update(position=[0, 0, 17], physics=0)
    data["objects"][24]["physics"] = 2
    path.write_text(json.dumps(data))
    return digest(path)


def seed_breakables(client):
    # Two separated raised decks on Lockout. Each start has a Normal
    # crate to its right and a breakable Fixed crate to its left.
    path = slot(client)
    path.parent.mkdir()
    rows = []
    for x in (7, -9):
        for piece, dx, dz, normal, fragile in ((3, 0, -.125, False, False), (14, 0, .01, False, False),
                                                (1, .9, .375, True, False), (1, -.9, .375, False, True)):
            rows.append(dict(piece=piece, position=[x+dx, 0, -4+dz],
                             rotation=[0, 0, 1.57079633 if piece == 14 else 0],
                             color=1 if fragile else 0, physics=0 if normal else 1,
                             id=len(rows)+1, breakable=fragile, source_definition=0))
    path.write_text(json.dumps(dict(format="H2FORGE3", map="lockout.map", objects=rows)))
    return digest(path)


def seed_monitors(client):
    # Face the two cameras across a single raised platform in Lockout.
    path = slot(client)
    path.parent.mkdir()
    rows = []
    for piece, x, z, yaw in ((3, -8, -4.125, 0), (14, -8.75, -3.99, 0), (14, -7.25, -3.99, 3.1415926)):
        rows.append(dict(piece=piece, position=[x, 0, z], rotation=[0, 0, yaw],
                         color=0, physics=1, id=len(rows)+1))
    path.write_text(json.dumps(dict(format="H2FORGE2", map="lockout.map", objects=rows)))
    return digest(path)


def check_monitors(clients, host, guest):
    # Match the actual shell submission to the other user's camera, not a
    # cached spawn position. Neither the lens nor the biped should draw over
    # its owner's eye. The avatar trace is emitted at world submission.
    camera = re.compile(r"ONLINE Forge camera slot=(\d+) x=(\S+) y=(\S+) z=(\S+)")
    shell = re.compile(r"ONLINE Forge avatar viewer=(\d+) slot=(\d+) model=monitor vertices=3618 "
                       r"x=(\S+) y=(\S+) z=(\S+)")

    def visible(viewer, editor, offset=0):
        cameras = camera.findall(editor.trace())
        samples = shell.findall(viewer.trace()[offset:])
        return cameras and samples and samples[-1][0] != samples[-1][1] and samples[-1][1:] == cameras[-1]

    wait_for(lambda: visible(host, guest) and visible(guest, host), "both remote Monitor models", 50, clients)
    def eye(client):
        return tuple(map(float, camera.findall(client.trace())[-1][1:]))

    origin = eye(guest)
    if math.dist(origin, eye(host)) < .5:
        raise RuntimeError("The two Monitors acquired the same pregame camera")
    both(clients, lambda c: c.shot("monitors"))
    start = len(host.trace())
    # Flight checks held keys once per frame. A menu-style tap can begin
    # and end in the same event batch on the software renderer.
    keyboard = guest.keyboard
    keyboard.window = None
    keyboard.focus()
    key = keyboard.x.XKeysymToKeycode(keyboard.display, keyboard.x.XStringToKeysym(b"e"))
    if not key or not keyboard.xt.XTestFakeKeyEvent(keyboard.display, key, 1, 0):
        raise RuntimeError("Could not start flying")
    keyboard.x.XFlush(keyboard.display)
    try:
        wait_for(lambda: eye(guest)[2] > origin[2] + .05, "local Monitor flight", 12, clients)
    finally:
        keyboard.xt.XTestFakeKeyEvent(keyboard.display, key, 0, 0)
        keyboard.x.XFlush(keyboard.display)
    wait_for(lambda: visible(host, guest, start), "Monitor at the moved guest camera", 25, clients)
    host.shot("flying")
    slot_id = camera.findall(guest.trace())[-1][0]
    for editor, viewer in ((guest, host), (host, guest)):
        remote = camera.findall(editor.trace())[-1][0]
        before = len(viewer.trace())
        editor.key("F1", 1)
        viewer.wait(f"slot={remote} model=player vertices=", 35, before)
        viewer.shot("player")
        editor.shot("playtest")
        before = len(viewer.trace())
        editor.key("F1", 1)
        wait_for(lambda: visible(viewer, editor, before), "Monitor restored after playtest", 35, clients)
    if camera.findall(guest.trace())[-1][0] != slot_id:
        raise RuntimeError("Monitor changed ownership")
    for client in clients:
        if any(view == owner for view, owner, *_ in shell.findall(client.trace())):
            raise RuntimeError("Local Monitor covered its own camera")
    print("Both editors switched to their player bodies and back", flush=True)


def check_breakage(clients, guest):
    # Only the guest performs a player action. No test commands, synthetic
    # blast messages or direct mutations of the host world are involved.
    keyboard = guest.keyboard
    keyboard.window = None
    keyboard.focus()
    status(clients, "ONLINE Forge actor slot=", 60)
    # A retained menu window starts without relative mouse capture.
    # Click and release together, then allow the game to acquire the pointer.
    click = keyboard.xt.XTestFakeButtonEvent
    click.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    click.restype = ctypes.c_int
    if not click(keyboard.display, 1, 1, 0) or not click(keyboard.display, 1, 0, 0):
        raise RuntimeError("XTest could not capture the mouse")
    keyboard.x.XFlush(keyboard.display)
    time.sleep(1)
    move = keyboard.xt.XTestFakeRelativeMotionEvent
    move.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
    move.restype = ctypes.c_int
    pitch = re.compile(r"ONLINE Forge actor slot=(\d+) tick=\d+ pitch=(-?\S+)")
    for _ in range(50):
        if all(any(float(value) < -1.45 for _, value in pitch.findall(c.trace())[-4:]) for c in clients):
            break
        if not move(keyboard.display, 0, 100, 0):
            raise RuntimeError("XTest could not move the player's view")
        keyboard.x.XFlush(keyboard.display)
        time.sleep(.4)
    else:
        raise RuntimeError("Guest view did not reach the deck on both clients")
    if any("ONLINE Forge broken" in c.trace() for c in clients):
        raise RuntimeError("Piece broke before player action")
    guest.key("f", 1)
    event = re.compile(r"ONLINE Forge broken id=(\d+) revision=1\b")
    wait_for(lambda: all(event.search(c.trace()) for c in clients), "breakage on both clients", 75, clients)
    ids = {event.search(c.trace()).group(1) for c in clients}
    if len(ids) != 1 or not ids <= {"4", "8"}:
        raise RuntimeError("Peers broke different objects")
    broken = int(ids.pop())
    x = 7.9 if broken == 4 else -8.1
    pose = re.compile(rf"ONLINE Forge pose id={broken-1} revision=1 tick=\d+ height=\S+ x=(\S+)")

    def moved(client):
        after = client.trace().split(f"ONLINE Forge broken id={broken} ", 1)[-1]
        return any(abs(float(value)-x) > .05 for value in pose.findall(after))

    wait_for(lambda: all(moved(c) for c in clients), "replicated blast impulse", 65, clients)
    # The player snapshots above can be interpolated from older ticks. Compare
    # actual installed transforms using the host tick on the Forge packet.
    transform = re.compile(rf"ONLINE Forge impulse id={broken-1} tick=(\d+) x=(\S+) y=(\S+) z=(\S+) rotation=(\S+)")
    def matching_samples():
        samples = [{row for row in transform.findall(c.trace()) if abs(float(row[1])-x) > .05}
                   for c in clients]
        return samples[0] & samples[1]

    wait_for(matching_samples, "same motion tick and displaced pose on both clients", 30, clients)
    print("Matching host tick, XYZ and rotation", min(matching_samples(), key=lambda row: int(row[0])), flush=True)
    if any(set(event.findall(c.trace())) != {str(broken)} for c in clients):
        raise RuntimeError("Remote deck was damaged")
    print("Same broken piece", broken, "and displaced Normal crate", broken-1, flush=True)


def start(clients, db, server, play, objects, breakable, monitors):
    both(clients, go_online)
    both(clients, lambda c: c.keys("Down", "Return"))
    status(clients, "screen=219 selected=0 label=Forge Lockout")
    if play:
        both(clients, lambda c: c.key("Down"))
        status(clients, "label=Play Lockout")
    if objects:
        both(clients, lambda c: c.keys("Down", "Down"))
        status(clients, "label=Forge Headlong")
    both(clients, lambda c: c.key("Return"))
    status(clients, "screen=206 selected=0 label=Slot 1")
    both(clients, lambda c: c.key("Return"))
    status(clients, "screen=14 selected=")
    playlist = "forge-headlong" if objects else "forge-play-lockout" if play else "forge-lockout"
    wait_for(lambda: db.execute("SELECT COUNT(DISTINCT party) FROM party_members WHERE ready_playlist=?",
                                (playlist,)).fetchone()[0] == 2, "two ready Forge parties", 60, clients)
    status(clients, "screen=14 selected=0 label=START GAME")
    both(clients, lambda c: c.key("Return"))
    status(clients, "screen=210 selected=", 60)
    status(clients, "ONLINE waiting for matched players to load", 350)
    status(clients, "ONLINE match started with 2 real players", 260)
    code, stats = server.request("GET", "/v1/online/status")
    if code != 200 or stats["playing"] != {"users": 2, "guests": 0}:
        raise RuntimeError("Two real users were not playing")
    print("Rust service reports two playing users", flush=True)
    host, = [c for c in clients if "ONLINE Forge host" in c.trace()]
    guest, = [c for c in clients if "ONLINE Forge client" in c.trace()]
    count = 3 if monitors else 8 if breakable else (clients.index(host)+41) if play else 0
    cost = 55 if monitors else 210 if breakable else 20*count
    guest.wait(f"ONLINE Forge revision=1 objects={count} cost={cost}", 35)
    print("Received host layout", count, "pieces", flush=True)
    time.sleep(3)
    return host, guest


def live_copy(clients, kind, revision):
    # Both player views must report the same live generation, in the
    # corresponding native bank, with its hierarchy. A marker is insufficient.
    pattern = re.compile(rf"ONLINE Forge live {kind} id=(\d+) generation=(\d+) revision={revision}\b")
    wait_for(lambda: all(pattern.search(c.trace()) for c in clients),
             f"live {kind} on both clients", 85, clients)
    records = {pattern.search(c.trace()).groups() for c in clients}
    if len(records) != 1:
        raise RuntimeError("Native copy generation differs between clients")
    return tuple(map(int, records.pop()))


def check_landing(clients):
    # A unit block landing on a unit block at 15 should stay centered at 16
    # on both machines for at least a second of gameplay.
    status(clients, "ONLINE Forge falling id=1 revision=1", 60)
    sample = re.compile(r"ONLINE Forge pose id=1 revision=1 tick=(\d+) height=(\S+)")

    def settled(client):
        poses = sample.findall(client.trace())[-3:]
        return (len(poses) == 3 and int(poses[-1][0]) - int(poses[0][0]) >= 30
                and all(abs(float(z) - 16) < .025 for _, z in poses))

    wait_for(lambda: all(settled(c) for c in clients), "same landing on both clients", 65, clients)


def build(clients, host, guest, objects, copies, anchored, crossmap):
    paths = [slot(c, "headlong" if objects and not crossmap else "lockout") for c in clients]
    if any(path.exists() for path in paths):
        raise RuntimeError("Joining wrote a slot")
    for revision, builder, price in ((2, guest, 100 if objects else 20), (3, host, 130 if objects else 40)):
        # Insert always creates, including when the reticle already hits a piece.
        category = ["Up"] * (1 if copies else 2) if objects else []
        choice = ["Down"] if objects and builder is host else []
        if crossmap:
            choice = ["Up", "Right", "Down", *choice]
        # Edit the held object through the property panel. Starting from
        # Normal, Right selects Fixed and Left wraps around to Phased.
        physics = ("x", *(["Down"] * 7), "Right" if builder is guest else "Left", "Escape") if anchored else ()
        for key in ("Insert", *category, "Return", *choice, "Return", *physics, "Return"):
            builder.key(key, .75)
        status(clients, f"ONLINE Forge revision={revision} objects={revision-1} cost={price}", 55)
        if copies and revision == 2:
            first_vehicle = live_copy(clients, "vehicle", revision)
        if copies and revision == 3:
            roots = [live_copy(clients, kind, revision) for kind in ("vehicle", "prop")]
            if roots[0] != first_vehicle:
                raise RuntimeError("Adding the prop replaced the vehicle")
    both(clients, lambda c: c.key("F5"))
    wait_for(lambda: all(path.is_file() for path in paths), "both manual saves", 40, clients)
    document = json.loads(paths[0].read_bytes())
    saved = document["objects"]
    if crossmap and (document["format"] != "H2FORGE3" or not document.get("source_catalog")):
        raise RuntimeError("Imported copies lost their source catalog on save")
    if digest(paths[0]) != digest(paths[1]) or len(saved) != 2:
        raise RuntimeError("The two local copies differ")
    print("Identical layouts", digest(paths[0]), flush=True)
    if objects:
        expected = [20, 21] if copies else [18, 19]
        if [o["piece"] for o in saved] != expected or saved[0]["placement"] == saved[1]["placement"]:
            raise RuntimeError("Missing native map placements")
        print("Map rows", [o["placement"] for o in saved], flush=True)
        if copies:
            modes = [o["physics"] for o in saved]
            if ([o["id"] for o in saved] != [r[0] for r in roots] or roots[0][1] == roots[1][1]
                    or modes != ([1, 2] if anchored else [0, 0])):
                raise RuntimeError("Copies lack independent bodies or selected physics modes")
            print("Vehicle and prop physics", modes, flush=True)
            if crossmap:
                for obj, kind in zip(saved, ("vehicle", "prop")):
                    definition = obj["source_definition"]
                    if not definition:
                        raise RuntimeError("Missing cross-map definition")
                    for client in clients:
                        if not re.search(rf"ONLINE Forge live {kind} id={obj['id']} generation=\d+ "
                                         rf"revision=3 donor=headlong definition={definition}\b", client.trace()):
                            raise RuntimeError("Foreign copy lost donor or tag in live presentation")
                print("Confirmed Headlong definitions on Lockout", flush=True)
    # Only the requesting player should be teleported on the host.
    guest.key("F1")
    host.wait("ONLINE Forge player mode slot=", 40)
    guest.key("w", 1)
    guest.key("F1", 1)
    # The last category stays selected. Wrap from Map objects to Blocks.
    category = ["Down"] * (1 if copies else 2) if objects else []
    # Opening the palette commits the held block without a third consecutive
    # Return press or a save. Check the resulting revision on both peers.
    for key in ("Insert", *category, "Return", "Return", "Insert"):
        guest.key(key, 1)
    status(clients, f"ONLINE Forge revision=4 objects=3 cost={150 if objects else 60}", 60)
    if copies and roots != [live_copy(clients, kind, 4) for kind in ("vehicle", "prop")]:
        raise RuntimeError("An unrelated edit replaced a live object")
    if any(len(json.loads(path.read_bytes())["objects"]) != 2 for path in paths):
        raise RuntimeError("Editing implicitly replaced a saved layout")


def run(args):
    work = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    state = work / "state"
    catalog = ROOT / "multiplayer/master_server/examples/matchmaking-forge.json"
    print("Owned scratch", work, flush=True)
    for path in (args.game, args.server, catalog):
        print(path.name, digest(path), flush=True)
    server = Server(args.server, state, work, catalog)
    try:
        if server.host != "127.0.0.1":
            raise RuntimeError("Expected a private loopback listener")
        endpoint = f"http://{server.host}:{server.port}"
        with closing(sqlite3.connect(state / "registry.sqlite3")) as db:
            with credentials(db, endpoint, work, names=("Builder One", "Builder Two")) as auth:
                clients = [Client(args.game, args.maps, identity) for identity in auth]
                for client in clients:
                    client.env["HALO2_TRACE_FORGE"] = "1"
                    if args.breakable:
                        client.env["SDL_MOUSE_RELATIVE_MODE_WARP"] = "1"
                seeded = [seed(c, i+41) for i, c in enumerate(clients)] if args.play else []
                if args.breakable:
                    seeded = [seed_breakables(c) for c in clients]
                if args.monitors:
                    seeded = [seed_monitors(c) for c in clients]
                with clients[0], clients[1]:
                    try:
                        copies = args.copies or args.anchored or args.crossmap
                        objects = args.objects or copies
                        play = args.play or args.breakable
                        host, guest = start(clients, db, server, play, objects and not args.crossmap,
                                            args.breakable, args.monitors)
                        if args.monitors:
                            check_monitors(clients, host, guest)
                            if seeded != [digest(slot(c)) for c in clients]:
                                raise RuntimeError("Monitor movement changed a save")
                        elif play:
                            if args.breakable:
                                check_breakage(clients, guest)
                            else:
                                check_landing(clients)
                                both(clients, lambda c: c.keys("Insert", "w", "space"))
                                time.sleep(10)
                            if seeded != [digest(slot(c)) for c in clients] or any(
                                    "ONLINE Forge revision=2" in c.trace() for c in clients):
                                raise RuntimeError("Play-only room edited the map")
                        else:
                            build(clients, host, guest, objects, copies, args.anchored, args.crossmap)
                        code, stats = server.request("GET", "/v1/online/status")
                        if code != 200 or stats["playing"] != {"users": 2, "guests": 0}:
                            raise RuntimeError("Two players did not remain in the room")
                        if any(c.process.poll() is not None for c in clients):
                            raise RuntimeError("Client exited during the exercise")
                        mode = next((name for name in ("play", "copies", "anchored", "objects", "crossmap", "breakable", "monitors")
                                     if getattr(args, name)), "edit")
                        print("PASS Forge ONLINE", mode, flush=True)
                    finally:
                        for client in clients:
                            print(client.root.name, client.process.pid, client.process.poll(), flush=True)
                            for line in client.trace().splitlines():
                                if line.startswith(("Theater menu screen=", "ONLINE ", "error:", "Forge launch failed:")):
                                    print(line[:180], flush=True)
    finally:
        server.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game", "maps", "server"):
        parser.add_argument("--" + name, required=True, type=lambda v: Path(v).resolve(strict=True))
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--play", action="store_true")
    modes.add_argument("--objects", action="store_true")
    modes.add_argument("--copies", action="store_true")
    modes.add_argument("--anchored", action="store_true")
    modes.add_argument("--crossmap", action="store_true")
    modes.add_argument("--breakable", action="store_true")
    modes.add_argument("--monitors", action="store_true")
    run(parser.parse_args())

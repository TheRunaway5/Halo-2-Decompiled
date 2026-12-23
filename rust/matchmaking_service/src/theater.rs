//! Theater uses the signed-in player and current party from the service.
//! Uploads remain invisible until their last ordered chunk is committed.
use super::*;
use base64::{Engine, engine::general_purpose::STANDARD};
use database::failure;
use rusqlite::params;
const BLOCK: i64 = 512 * 1024;
const INVALID: Error = Error(400, "Invalid Theater request");
const UNAVAILABLE: Error = Error(404, "Theater file or party unavailable");

pub(super) fn schema(db: &Connection) -> Result<()> {
    db.execute_batch("
        CREATE TABLE IF NOT EXISTS theater_files(
          id TEXT PRIMARY KEY,owner TEXT NOT NULL REFERENCES players(id),party TEXT REFERENCES parties(id) ON DELETE CASCADE,
          kind TEXT NOT NULL,name TEXT NOT NULL,description TEXT NOT NULL,
          size INTEGER NOT NULL,received INTEGER NOT NULL DEFAULT 0,expires INTEGER,
          playing INTEGER NOT NULL DEFAULT 0,tick INTEGER NOT NULL DEFAULT 0,rate INTEGER NOT NULL DEFAULT 0);
        CREATE INDEX IF NOT EXISTS theater_owner ON theater_files(owner);
        CREATE INDEX IF NOT EXISTS theater_expiry ON theater_files(expires);
        CREATE UNIQUE INDEX IF NOT EXISTS theater_party ON theater_files(party);
        CREATE TABLE IF NOT EXISTS theater_blocks(
          file TEXT NOT NULL REFERENCES theater_files(id) ON DELETE CASCADE,
          offset INTEGER NOT NULL,body BLOB NOT NULL,PRIMARY KEY(file,offset));
        CREATE TABLE IF NOT EXISTS theater_recommendations(
          file TEXT NOT NULL REFERENCES theater_files(id) ON DELETE CASCADE,
          player TEXT NOT NULL REFERENCES players(id),sender TEXT NOT NULL REFERENCES players(id),PRIMARY KEY(file,player));
        CREATE TABLE IF NOT EXISTS theater_viewers(
          file TEXT NOT NULL REFERENCES theater_files(id) ON DELETE CASCADE,
          player TEXT NOT NULL REFERENCES players(id),expires INTEGER NOT NULL,PRIMARY KEY(file,player));
    ").map_err(failure)
}

impl Runtime {
    pub(super) fn theater_maintenance(&mut self) -> Result<()> {
        let time = Instant::now();
        if time >= self.next_theater_cleanup {
            self.next_theater_cleanup = time + std::time::Duration::from_secs(30);
            // Expired uploads and disconnected hosts must release private
            // content even when no further uploads are attempted.
            self.db
                .execute(
                    "DELETE FROM theater_files WHERE expires<=?",
                    [database::wall_now()?],
                )
                .map_err(failure)?;
        }
        Ok(())
    }

    pub fn theater(&mut self, header: &str, body: Value) -> Result<Value> {
        let clock = self.clock()?;
        let auth = self.account("auth", json!({"header":header,"rate":false}), &clock)?;
        self.account(
            "budget",
            json!({"player":auth["player"],"bucket":"theater"}),
            &clock,
        )?;
        let who = auth["player"].as_str().ok_or(INVALID)?;
        let tx = self
            .db
            .transaction_with_behavior(TransactionBehavior::Immediate)
            .map_err(failure)?;
        let reply = command(&tx, who, &body, clock.wall)?;
        tx.commit().map_err(failure)?;
        Ok(reply)
    }
}
fn text<'a>(value: &'a Value, limit: usize) -> Result<&'a str> {
    value
        .as_str()
        .filter(|s| s.len() <= limit && !s.chars().any(char::is_control))
        .ok_or(INVALID)
}
fn number(v: &Value, max: i64) -> Result<i64> {
    v.as_i64().filter(|n| (0..=max).contains(n)).ok_or(INVALID)
}
fn command(db: &Connection, who: &str, b: &Value, now: i64) -> Result<Value> {
    let action = text(&b["action"], 16)?;
    let party = || -> Result<(String, String)> {
        db.query_row("SELECT p.id,p.leader FROM party_members m JOIN parties p ON p.id=m.party WHERE m.player=?",
            [who],|r| Ok((r.get(0)?,r.get(1)?))).optional().map_err(failure)?.ok_or(UNAVAILABLE)
    };
    let visible = |id: &str| -> Result<bool> {
        db.query_row("SELECT EXISTS(SELECT 1 FROM theater_files f WHERE id=?1 AND party IS NULL AND received=size
          AND NOT EXISTS(SELECT 1 FROM player_friend_blocks WHERE (player=?2 AND target=f.owner) OR (player=f.owner AND target=?2)))",
            params![id,who],|r|r.get(0)).map_err(failure)
    };
    match action {
        "list" => {
            let mut stmt=db.prepare("SELECT f.id,f.kind,f.name,f.description,f.owner=?1,p.screen_name,r.file IS NOT NULL
              FROM theater_files f JOIN player_profiles p ON p.player=f.owner
              LEFT JOIN theater_recommendations r ON r.file=f.id AND r.player=?1
              WHERE f.party IS NULL AND f.size=f.received AND NOT EXISTS(
                SELECT 1 FROM player_friend_blocks WHERE (player=?1 AND target=f.owner) OR (player=f.owner AND target=?1))
              ORDER BY (f.owner=?1) DESC,(r.file IS NOT NULL) DESC,f.rowid DESC LIMIT 128").map_err(failure)?;
            let rows=stmt.query_map([who],|row| Ok(json!({
                "id":row.get::<_,String>(0)?,"kind":row.get::<_,String>(1)?,"name":row.get::<_,String>(2)?,
                "description":row.get::<_,String>(3)?,"mine":row.get::<_,bool>(4)?,
                "owner":row.get::<_,String>(5)?,"recommended":row.get::<_,bool>(6)?
            }))).map_err(failure)?;
            return Ok(
                json!({"files":rows.collect::<rusqlite::Result<Vec<_>>>().map_err(failure)?}),
            );
        }
        "begin" => {
            let size = number(&b["size"], 64 << 20)?;
            let name = text(&b["name"], 48)?;
            let description = text(&b["description"], 160)?;
            let kind = text(&b["kind"], 16)?;
            let private = b["private"].as_bool().ok_or(INVALID)?;
            if size < 8
                || !matches!(kind, "film" | "clip" | "screenshot")
                || (private && kind == "screenshot")
            {
                return Err(INVALID);
            }
            db.execute("DELETE FROM theater_files WHERE expires<=?", [now])
                .map_err(failure)?;
            let room = if private {
                let (room, leader) = party()?;
                if leader != who {
                    return Err(Error(403, "Only the party leader can host"));
                }
                db.execute("DELETE FROM theater_files WHERE party=?", [&room])
                    .map_err(failure)?;
                Some(room)
            } else {
                None
            };
            db.execute(
                "DELETE FROM theater_files WHERE owner=? AND received<size",
                [who],
            )
            .map_err(failure)?;
            let full:bool=db.query_row("SELECT count(*)>=12 OR coalesce(sum(size),0)+?2>268435456 FROM theater_files WHERE owner=?1",
                params![who,size],|r|r.get(0)).map_err(failure)?;
            if full {
                return Err(Error(409, "File Share is full"));
            }
            let id: String = db
                .query_row("SELECT lower(hex(randomblob(16)))", [], |r| r.get(0))
                .map_err(failure)?;
            db.execute("INSERT INTO theater_files(id,owner,party,kind,name,description,size,expires) VALUES(?,?,?,?,?,?,?,?)",
                params![id,who,room,kind,name,description,size,now+600]).map_err(failure)?;
            return Ok(json!({"id":id}));
        }
        "join" => {
            let (room, leader) = party()?;
            let id:String=db.query_row("SELECT id FROM theater_files WHERE party=? AND owner=? AND received=size AND expires>?",
                params![room,leader,now],|r|r.get(0)).optional().map_err(failure)?.ok_or(UNAVAILABLE)?;
            return Ok(json!({"id":id}));
        }
        _ => {}
    }
    let id = text(&b["id"], 32)?;
    let offset = || number(&b["offset"], 64 << 20);
    match action {
        "put" => {
            let pos = offset()?;
            let (size, private, kind): (i64, bool, String) = db
                .query_row(
                    "SELECT size,party IS NOT NULL,kind FROM theater_files
                WHERE id=? AND owner=? AND received=? AND received<size AND expires>?",
                    params![id, who, pos, now],
                    |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)),
                )
                .optional()
                .map_err(failure)?
                .ok_or(UNAVAILABLE)?;
            let bytes = STANDARD
                .decode(text(&b["data"], 704 * 1024)?)
                .map_err(|_| INVALID)?;
            if bytes.len() as i64 != (size - pos).min(BLOCK) {
                return Err(INVALID);
            }
            if pos == 0 {
                let valid = if kind == "screenshot" {
                    bytes.starts_with(b"\x89PNG\r\n\x1a\n")
                } else {
                    bytes.starts_with(b"H2FILM01") || bytes.starts_with(b"H2FILM02")
                };
                if !valid {
                    return Err(INVALID);
                }
            }
            let next = pos + bytes.len() as i64;
            let expiry = if next < size {
                Some(now + 600)
            } else if private {
                Some(now + 90)
            } else {
                None
            };
            db.execute(
                "INSERT INTO theater_blocks VALUES(?,?,?)",
                params![id, pos, bytes],
            )
            .map_err(failure)?;
            db.execute(
                "UPDATE theater_files SET received=?,expires=? WHERE id=?",
                params![next, expiry, id],
            )
            .map_err(failure)?;
        }
        "get" => {
            if !visible(id)? {
                let (room, leader) = party()?;
                let ok:bool=db.query_row("SELECT EXISTS(SELECT 1 FROM theater_files WHERE id=? AND party=? AND owner=? AND size=received AND expires>?)",
                    params![id,room,leader,now],|r|r.get(0)).map_err(failure)?;
                if !ok {
                    return Err(UNAVAILABLE);
                }
            }
            let (size,data):(i64,Vec<u8>)=db.query_row("SELECT size,body FROM theater_files JOIN theater_blocks ON file=id WHERE id=? AND offset=?",
                params![id,offset()?],|r|Ok((r.get(0)?,r.get(1)?))).optional().map_err(failure)?.ok_or(UNAVAILABLE)?;
            return Ok(json!({"size":size,"data":STANDARD.encode(data)}));
        }
        "delete" => {
            if db
                .execute(
                    "DELETE FROM theater_files WHERE id=? AND owner=?",
                    params![id, who],
                )
                .map_err(failure)?
                == 0
            {
                return Err(UNAVAILABLE);
            }
        }
        "recommend" => {
            // The friends list exposes a public history ID, just like party
            // invitations. Only the database uses the internal player key.
            let recipient = text(&b["recipient"], 64)?;
            let to: String = db
                .query_row(
                    "SELECT player FROM history_players WHERE public_id=?",
                    [recipient],
                    |r| r.get(0),
                )
                .optional()
                .map_err(failure)?
                .ok_or(UNAVAILABLE)?;
            let ok:bool=db.query_row("SELECT EXISTS(SELECT 1 FROM player_friendships WHERE low=min(?1,?2) AND high=max(?1,?2)
                AND accepted=1 AND NOT EXISTS(SELECT 1 FROM player_friend_blocks WHERE (player=?1 AND target=?2) OR (player=?2 AND target=?1)))",
                params![who,to],|r|r.get(0)).map_err(failure)?;
            if !ok || !visible(id)? {
                return Err(Error(403, "Choose an accepted friend and a public file"));
            }
            db.execute(
                "INSERT OR REPLACE INTO theater_recommendations VALUES(?,?,?)",
                params![id, to, who],
            )
            .map_err(failure)?;
        }
        "leave" => {
            db.execute(
                "DELETE FROM theater_viewers WHERE file=? AND player=?",
                params![id, who],
            )
            .map_err(failure)?;
            db.execute(
                "DELETE FROM theater_files WHERE id=? AND owner=? AND party IS NOT NULL",
                params![id, who],
            )
            .map_err(failure)?;
        }
        "sync" => {
            let (room, leader) = party()?;
            if who == leader && b["playing"].is_boolean() {
                let changed = db
                    .execute(
                        "UPDATE theater_files SET playing=?,tick=?,rate=?,expires=?
                    WHERE id=? AND party=? AND owner=? AND received=size AND expires>?",
                        params![
                            b["playing"].as_bool(),
                            number(&b["tick"], 216000)?,
                            number(&b["rate"], 16000)?,
                            now + 90,
                            id,
                            room,
                            who,
                            now
                        ],
                    )
                    .map_err(failure)?;
                if changed == 0 {
                    return Err(UNAVAILABLE);
                }
            } else if !b["playing"].is_null() {
                return Err(Error(403, "Only the host controls playback"));
            }
            let mut status=db.query_row("SELECT playing,tick,rate FROM theater_files WHERE id=? AND owner=? AND party=? AND expires>? AND received=size",
                params![id,leader,room,now],|r|Ok(json!({"playing":r.get::<_,bool>(0)?,"tick":r.get::<_,i64>(1)?,"rate":r.get::<_,i64>(2)?})))
                .optional().map_err(failure)?.ok_or(UNAVAILABLE)?;
            db.execute(
                "INSERT OR REPLACE INTO theater_viewers VALUES(?,?,?)",
                params![id, who, now + 15],
            )
            .map_err(failure)?;
            let mut stmt=db.prepare("SELECT screen_name FROM theater_viewers v JOIN player_profiles p ON p.player=v.player
                JOIN party_members m ON m.player=v.player WHERE file=? AND m.party=? AND expires>? ORDER BY screen_name LIMIT 16").map_err(failure)?;
            let rows = stmt
                .query_map(params![id, room, now], |r| r.get::<_, String>(0))
                .map_err(failure)?;
            status["viewers"] = json!(
                rows.collect::<rusqlite::Result<Vec<_>>>()
                    .map_err(failure)?
            );
            return Ok(status);
        }
        _ => return Err(INVALID),
    }
    Ok(json!({"ok":true}))
}

#[cfg(test)]
mod tests {
    use super::*;
    fn login(rt: &mut Runtime, index: u32) -> (String, String) {
        let name = format!("Viewer{index}");
        let identity = Identity {
            provider: "discord".into(),
            subject: (100000000000000000u64 + index as u64).to_string(),
            username: name.to_ascii_lowercase(),
            steam_digest: None,
        };
        let login = rt.login(identity, json!({"screen_name":name})).unwrap();
        let bearer = format!("Bearer {}", login["token"].as_str().unwrap());
        let who = rt.session(&bearer).unwrap()["player"]
            .as_str()
            .unwrap()
            .to_owned();
        (bearer, who)
    }
    #[test]
    fn theater_upload_bounds_and_expiry() {
        let mut rt = Runtime::open(Path::new(":memory:"), false, None).unwrap();
        let (a, _) = login(&mut rt, 4);
        let mut begin = json!({"action":"begin","size":(64<<20)+1,"kind":"film","name":"Match","description":"","private":false});
        assert!(rt.theater(&a, begin.clone()).is_err());
        begin["size"] = json!(BLOCK + 5);
        let key = rt.theater(&a, begin.clone()).unwrap()["id"].clone();
        let mut bytes = vec![0; BLOCK as usize];
        let mut put = json!({"action":"put","id":key,"offset":0,"data":STANDARD.encode(&bytes)});
        assert!(rt.theater(&a, put.clone()).is_err());
        bytes[..8].copy_from_slice(b"H2FILM02");
        put["data"] = json!(STANDARD.encode(&bytes));
        rt.theater(&a, put.clone()).unwrap();
        let get = json!({"action":"get","id":key,"offset":BLOCK});
        assert!(rt.theater(&a, get.clone()).is_err());
        put["offset"] = json!(BLOCK);
        put["data"] = json!(STANDARD.encode(b"final"));
        rt.theater(&a, put.clone()).unwrap();
        assert_eq!(rt.theater(&a, get).unwrap()["data"], put["data"]);
        rt.theater(&a, begin).unwrap();
        rt.db
            .execute("UPDATE theater_files SET expires=1 WHERE received<size", [])
            .unwrap();
        rt.theater_maintenance().unwrap();
        assert_eq!(
            rt.db
                .query_row("SELECT count(*) FROM theater_files", [], |r| r
                    .get::<_, i64>(0))
                .unwrap(),
            1
        );
    }
    #[test]
    fn theater_private_party_and_public_share() {
        let mut rt = Runtime::open(Path::new(":memory:"), false, None).unwrap();
        let (a, alice) = login(&mut rt, 1);
        let (b, bob) = login(&mut rt, 2);
        let (c, _) = login(&mut rt, 3);
        assert!(
            rt.theater("Bearer invalid", json!({"action":"list"}))
                .is_err()
        );
        let begin = json!({"action":"begin","name":"My film","description":"test","size":8,"private":false,"kind":"film"});
        let file = rt.theater(&a, begin.clone()).unwrap()["id"].clone();
        let list = json!({"action":"list"});
        assert_eq!(rt.theater(&b, list.clone()).unwrap()["files"], json!([]));
        let mut put =
            json!({"action":"put","id":file,"data":STANDARD.encode(b"H2FILM01"),"offset":0});
        assert!(rt.theater(&b, put.clone()).is_err());
        rt.theater(&a, put.clone()).unwrap();
        assert!(rt.theater(&a, put.clone()).is_err());
        let mut get = json!({"action":"get","id":file,"offset":0});
        assert_eq!(rt.theater(&b, get.clone()).unwrap()["data"], put["data"]);
        let public_bob: String = rt
            .db
            .query_row(
                "SELECT public_id FROM history_players WHERE player=?",
                [&bob],
                |r| r.get(0),
            )
            .unwrap();
        let rec = json!({"action":"recommend","id":file,"recipient":public_bob});
        assert!(rt.theater(&a, rec.clone()).is_err());
        rt.db
            .execute(
                "INSERT INTO player_friendships VALUES(min(?1,?2),max(?1,?2),?1,1)",
                params![alice, bob],
            )
            .unwrap();
        assert!(
            rt.theater(&a, json!({"action":"recommend","id":file,"recipient":bob}))
                .is_err()
        );
        rt.theater(&a, rec.clone()).unwrap();
        assert_eq!(
            rt.theater(&b, list.clone()).unwrap()["files"][0]["recommended"],
            true
        );
        rt.db
            .execute(
                "INSERT INTO player_friend_blocks(player,target) VALUES(?,?)",
                params![bob, alice],
            )
            .unwrap();
        assert!(rt.theater(&a, rec).is_err());
        assert_eq!(rt.theater(&b, list.clone()).unwrap()["files"], json!([]));
        assert!(rt.theater(&b, get.clone()).is_err());
        rt.db
            .execute("DELETE FROM player_friend_blocks WHERE player=?", [&bob])
            .unwrap();
        let delete = json!({"action":"delete","id":file});
        assert!(rt.theater(&b, delete.clone()).is_err());
        rt.theater(&a, delete).unwrap();
        rt.db
            .execute("INSERT INTO parties VALUES('abc',?,1)", [&alice])
            .unwrap();
        rt.db.execute("INSERT INTO party_members(player,party,handle) VALUES(?1,'abc','one'),(?2,'abc','two')",params![alice,bob]).unwrap();
        let mut host = begin;
        host["private"] = json!(true);
        assert!(rt.theater(&b, host.clone()).is_err());
        let room = rt.theater(&a, host).unwrap()["id"].clone();
        put["id"] = room.clone();
        get["id"] = room.clone();
        rt.theater(&a, put).unwrap();
        assert_eq!(rt.theater(&b, list).unwrap()["files"], json!([]));
        assert!(rt.theater(&c, get.clone()).is_err());
        assert_eq!(
            rt.theater(&b, json!({"action":"join"})).unwrap()["id"],
            room
        );
        rt.theater(&b, get.clone()).unwrap();
        let sync = json!({"action":"sync","id":room,"playing":true,"tick":345,"rate":500});
        assert!(rt.theater(&b, sync.clone()).is_err());
        rt.theater(&a, sync).unwrap();
        let view = rt.theater(&b, json!({"action":"sync","id":room})).unwrap();
        assert_eq!(view["tick"], 345);
        assert_eq!(view["rate"], 500);
        assert_eq!(view["viewers"].as_array().unwrap().len(), 2);
        rt.db
            .execute("DELETE FROM party_members WHERE player=?", [&bob])
            .unwrap();
        assert!(rt.theater(&b, get).is_err());
        rt.theater(&a, json!({"action":"leave","id":room})).unwrap();
        assert!(rt.theater(&a, json!({"action":"join"})).is_err());
    }
}

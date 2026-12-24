#!/usr/bin/env python3
"""A pretend Discord and GitHub for the tests. The first part of the address says how it should behave."""
import hashlib, http.server, json, sys, time, urllib.parse
PORT = int(sys.argv[1]); BASE = f"http://127.0.0.1:{PORT}"
FILES = {"exefs.nsp": b"new module" * 5000, "dockview-go.ovl": b"new overlay" * 900, "dockview-go.nro": b"new app" * 90000}
SUMS = "".join(f"{hashlib.sha256(d).hexdigest()} *{n}\n" for n, d in FILES.items())
asked = {}
shown = set()

class Fake(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, data, **head):
        data = data if isinstance(data, bytes) else (data if isinstance(data, str) else json.dumps(data)).encode()
        self.send_response(code)
        for k, v in head.items(): self.send_header(k, v)
        self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def do_GET(self):
        _, how, *rest = self.path.split("/"); path = "/".join(rest)
        if path == "latest":
            if how == "none": return self.send(404, {})
            if how == "broken": return self.send(200, "<html>")
            names = [*FILES, "SHA256SUMS"] if how != "partial" else [*FILES]
            host = "http://127.0.0.1:1/elsewhere/" if how == "elsewhere" else f"{BASE}/{how}/files/"
            return self.send(200, {"tag_name": "v0.1.0" if how == "same" else "v0.10.0", "assets": [{"name": n, "browser_download_url": host + n} for n in names]})
        if path.startswith("files/"): return self.send(302, "moved", Location=f"{BASE}/{how}/real/{path[6:]}")
        if path == "real/SHA256SUMS": return self.send(200, SUMS)
        if path.startswith("real/"):
            data = FILES[path[5:]]
            return self.send(200, data[:-1] + b"X" if how == "damaged" and path.endswith(".nro") else data)
        if path == "oauth2/@me":
            ok = self.headers.get("Authorization") == "Bearer ACCESS"
            return self.send(200 if ok else 401, {"user": {"username": "melodi", "global_name": "Melodi Ünï"}} if ok else {})
        self.send(404, {})
    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"])).decode(); _, how, *rest = self.path.split("/"); path = "/".join(rest)
        form = dict(urllib.parse.parse_qsl(body))
        if how == "down": return self.send(503, {"message": "busy"})
        if how == "module": return self.module(path, body, form)
        if path == "oauth2/device/authorize":
            if how == "phish": return self.send(200, {"device_code": "D", "user_code": "A", "verification_uri_complete": "https://discord.com.evil.example/x"})
            return self.send(200, {"device_code": "D&=+/ü", "user_code": "ABCD-EFGH", "verification_uri_complete": "https://discord.com/activate?user_code=ABCD-EFGH", "interval": 2, "expires_in": 300})
        if path == "oauth2/token":
            if form["grant_type"] == "refresh_token":
                return self.send(200, {"refresh_token": "NEXT", "access_token": "ACCESS"}) if form["refresh_token"] == "FIRST" else self.send(400, {"error": "invalid_grant"})
            assert form["device_code"] == "D&=+/ü", form
            asked[how] = asked.get(how, 0) + 1
            if how == "refuse": return self.send(400, {"error": "access_denied"})
            if asked[how] == 1: return self.send(400, {"error": "authorization_pending"})
            return self.send(200, {"refresh_token": "FIRST", "access_token": "ACCESS", "id_token": "x" * 9000})
        if path == "users/@me/headless-sessions":
            a = json.loads(body)["activities"][0]; assert a["name"] == "DockView Go test"
            return self.send(200, {"token": "SESSION\"1"})
        if path == "users/@me/headless-sessions/delete":
            print("deleted" if json.loads(body) == {"token": "SESSION\"1"} else "WRONG delete", flush=True); return self.send(204, "")
        self.send(404, {})

    def module(self, path, body, form):
        """Strict: every key works once or never, and a wrong request is written down."""
        def bad(why): print("WRONG", path, why, flush=True); return self.send(500, {})
        if path == "oauth2/token":
            old = form.get("refresh_token", "")
            if old == "USED-UP":
                asked[old] = asked.get(old, 0) + 1
                return bad("asked again with a dead login") if asked[old] > 1 else self.send(400, {"error": "invalid_grant"})
            n = int(old.split("-")[1])
            Fake.access = f"KEY-{n + 1}"
            return self.send(200, {"access_token": Fake.access, "refresh_token": f"LOGIN-{n + 1}", "expires_in": 604800})
        if path == "oauth2/token/revoke":
            Fake.revoked = form["token"]; return self.send(200, {})
        if self.headers.get("Authorization") != f"Bearer {Fake.access}": return self.send(401, {})
        d = json.loads(body)
        if path == "users/@me/headless-sessions/delete":
            if d["token"].startswith("OLDKEY-"): return self.send(204, "")
            if d["token"] not in shown: return bad("deleted twice: " + d["token"])
            shown.remove(d["token"]); return self.send(204, "")
        if path == "users/@me/headless-sessions":
            a = d["activities"][0]
            if a["name"] != 'Smash "Ultimate"' or a["application_id"] != "1585396236863938602": return bad("activity")
            late = time.time() - a["timestamps"]["start"] / 1000
            if not 990 < late < 1010 and not late > 600000: return bad(f"start is {late} s ago")
            if "token" in d:
                return self.send(200, {"token": d["token"]}) if d["token"] in shown else bad("unknown key")
            if shown: return bad("two at once")
            Fake.n += 1; key = f"SESSION-{Fake.n:04}"; shown.add(key)
            return self.send(200, {"token": key})
        return bad("unknown")
    access, n, revoked = None, 0, None

http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Fake).serve_forever()

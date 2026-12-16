"""
Get a TickTick Open API access token for the Inkplate Hub.

1. Register an app at https://developer.ticktick.com/manage
   and set its OAuth redirect URL to  http://localhost:8080/callback
2. Run:  python tools/ticktick_token.py <client_id> <client_secret>
3. Log in in the browser window that opens and allow access.
4. Copy the printed token, expiry date and list id into include/credentials.h

The token is valid for about 180 days; the display warns 14 days before
it expires (if tickTickTokenExpires is set). Run this script again then,
or when the display shows "TickTick Token abgelaufen".

Only uses the Python standard library.
"""

import base64
import datetime
import http.server
import json
import secrets
import sys
import urllib.parse
import urllib.request
import webbrowser

REDIRECT_URI = "http://localhost:8080/callback"
SCOPE = "tasks:read"


def wait_for_code(expected_state):
    """Runs a one-shot local web server and returns the ?code= of the OAuth redirect."""
    result = {}

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            query = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
            result["code"] = query.get("code", [None])[0]
            result["state"] = query.get("state", [None])[0]
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.end_headers()
            self.wfile.write(b"Done, you can close this window and go back to the terminal.")

        def log_message(self, *args):
            pass

    server = http.server.HTTPServer(("localhost", 8080), Handler)
    while "code" not in result:
        server.handle_request()
    server.server_close()

    if result["state"] != expected_state:
        sys.exit("OAuth state mismatch, aborting.")
    if not result["code"]:
        sys.exit("No authorization code received (access denied?).")
    return result["code"]


def get_token(client_id, client_secret, code):
    data = urllib.parse.urlencode({
        "code": code,
        "grant_type": "authorization_code",
        "scope": SCOPE,
        "redirect_uri": REDIRECT_URI,
    }).encode()
    basic = base64.b64encode(f"{client_id}:{client_secret}".encode()).decode()
    req = urllib.request.Request(
        "https://ticktick.com/oauth/token",
        data=data,
        headers={
            "Authorization": f"Basic {basic}",
            "Content-Type": "application/x-www-form-urlencoded",
        },
    )
    with urllib.request.urlopen(req) as resp:
        return json.load(resp)


def list_projects(token):
    req = urllib.request.Request(
        "https://api.ticktick.com/open/v1/project",
        headers={"Authorization": f"Bearer {token}"},
    )
    with urllib.request.urlopen(req) as resp:
        return json.load(resp)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    client_id, client_secret = sys.argv[1], sys.argv[2]

    state = secrets.token_urlsafe(16)
    auth_url = "https://ticktick.com/oauth/authorize?" + urllib.parse.urlencode({
        "client_id": client_id,
        "scope": SCOPE,
        "state": state,
        "redirect_uri": REDIRECT_URI,
        "response_type": "code",
    })
    print("Opening browser for TickTick login. If it does not open, visit:\n" + auth_url + "\n")
    webbrowser.open(auth_url)

    code = wait_for_code(state)
    token_info = get_token(client_id, client_secret, code)
    token = token_info["access_token"]
    expires_in = int(token_info.get("expires_in", 0))

    # show what TickTick sent back (values hidden), to see if a refresh token exists
    print("Token response fields: " + ", ".join(sorted(token_info.keys())))
    if token_info.get("refresh_token"):
        print("-> TickTick sent a refresh_token: automatic renewal on the device would be possible.")
    else:
        print("-> No refresh_token: rerun this script when the token expires.")
    print()

    print("Put this into include/credentials.h:\n")
    print(f'char TICKTICK_TOKEN[] = "{token}";')
    if expires_in:
        # one day margin so the display warns rather than fails
        expires = datetime.date.today() + datetime.timedelta(seconds=expires_in) - datetime.timedelta(days=1)
        print(f'const char *tickTickTokenExpires = "{expires.isoformat()}";')
    else:
        print("// TickTick did not say when the token expires; leave tickTickTokenExpires empty")

    print("\nAvailable lists (use one id as tickTickProject):\n")
    print(f'  {"inbox":<28}  Inbox')
    for p in list_projects(token):
        if not p.get("closed"):
            print(f'  {p["id"]:<28}  {p["name"]}')


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""A stand-in for id.twitch.tv and api.twitch.tv, for tests on this computer: the documented answers, and the rules that
bite (a refresh token works once; an access token can end at any time). Usage: mock_twitch.py <port> [polls before approval] [a real live channel to put first in the followed ones] [the user's login] [a real channel that goes live at the third look]"""
import json, sys, threading, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

APPROVE = int(sys.argv[2]) if len(sys.argv) > 2 else 2
ME = sys.argv[4] if len(sys.argv) > 4 else 'banana_user'
lock = threading.Lock()
S = {'polls': 0, 'n': 0, 'access': set(), 'refresh': set(), 'codes': {}, 'said': [], 'renewals': 0, 'reused': 0, 'bad': [], 'revoked': 0, 'last': ''}
LANG = {'ko': '한국 방송', 'en': 'English stream', '': 'stream'}

def tokens():
    S['n'] += 1
    a, r = f"access{S['n']}", f"ref/resh+{S['n']}="  # (characters that must be URL encoded)
    S['access'].add(a); S['refresh'].add(r)
    return {'access_token': a, 'refresh_token': r, 'expires_in': 14400, 'scope': ['user:read:follows', 'user:write:chat'], 'token_type': 'bearer'}

def stream(i, lang='', game='Mock Game'):
    return {'id': str(i), 'user_id': str(1000 + i), 'user_login': f'mock_{i:03}', 'user_name': f'모의 채널 {i}', 'game_id': '7', 'game_name': game,
            'type': 'live', 'title': f'{LANG.get(lang, lang)} {i}', 'viewer_count': 5000 - i, 'thumbnail_url': f'https://static-cdn.jtvnw.net/previews-ttv/live_user_mock_{i:03}-{{width}}x{{height}}.jpg'}

class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def out(self, code, obj=None):
        b = b'' if obj is None else json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(code); self.send_header('Content-Type', 'application/json'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def token(self): return self.headers.get('Authorization', '').split(' ')[-1]
    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0))).decode()
        with lock: self.post(urllib.parse.urlparse(self.path).path, body)
    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        with lock: self.fetch(u.path, {k: v[0] for k, v in urllib.parse.parse_qs(u.query, keep_blank_values=True).items()})
    def post(self, path, body):
        if path.startswith('/helix'):
            if self.token() not in S['access'] or self.headers.get('Client-Id') != 'testclient': return self.out(401, {'error': 'Unauthorized', 'status': 401, 'message': 'Invalid OAuth token'})
            if path == '/helix/chat/messages':
                m = json.loads(body)
                if m['sender_id'] != '42' or not m['broadcaster_id'] or not m['message']: return self.out(400, {'message': 'bad request'})
                dup = m['message'] == S['last']; S['last'] = m['message']
                if not dup: S['said'].append(m)
                if m['message'] == 'bye': S['access'].clear(); S['refresh'].clear()  # (as if the user disconnected the app)
                return self.out(200, {'data': [{'message_id': '' if dup else 'x', 'is_sent': not dup, 'drop_reason': {'code': 'msg_duplicate', 'message': 'dup'} if dup else None}]})
            return self.out(404, {})
        f = {k: v[0] for k, v in urllib.parse.parse_qs(body).items()}
        if path == '/oauth2/device':
            if f.get('client_id') != 'testclient': return self.out(400, {'status': 400, 'message': 'invalid client'})
            if f.get('scopes') != 'user:read:follows user:write:chat': S['bad'].append('scopes ' + str(f.get('scopes')))
            S['polls'] = 0; c = f"device{len(S['codes'])}"; S['codes'][c] = True
            return self.out(200, {'device_code': c, 'expires_in': 1800, 'interval': 1, 'user_code': 'ABCDEFGH', 'verification_uri': 'https://www.twitch.tv/activate?public=true&device-code=ABCDEFGH'})
        if path == '/oauth2/token' and f.get('grant_type') == 'urn:ietf:params:oauth:grant-type:device_code':
            if not S['codes'].get(f.get('device_code')): return self.out(400, {'status': 400, 'message': 'invalid device code'})
            S['polls'] += 1
            if S['polls'] <= APPROVE: return self.out(400, {'status': 400, 'message': 'authorization_pending'})
            S['codes'][f['device_code']] = False
            return self.out(200, tokens())
        if path == '/oauth2/token' and f.get('grant_type') == 'refresh_token':
            if f.get('refresh_token') not in S['refresh']: S['reused'] += 1; return self.out(400, {'error': 'Bad Request', 'status': 400, 'message': 'Invalid refresh token'})
            S['refresh'].discard(f['refresh_token']); S['renewals'] += 1
            return self.out(200, tokens())
        if path == '/oauth2/revoke': S['access'].discard(f.get('token')); S['revoked'] += 1; return self.out(200)
        self.out(404, {})
    def fetch(self, path, q):
        if path == '/test/expire': S['access'].clear(); return self.out(200, {})
        if path == '/test/disconnect': S['access'].clear(); S['refresh'].clear(); return self.out(200, {})
        if path == '/test/state': return self.out(200, {k: (sorted(v) if isinstance(v, set) else v) for k, v in S.items()})
        if self.token() not in S['access']: return self.out(401, {'status': 401, 'message': 'invalid access token'})
        if path == '/oauth2/validate': return self.out(200, {'client_id': 'testclient', 'login': ME, 'scopes': [], 'user_id': '42', 'expires_in': 14000})
        if self.headers.get('Client-Id') != 'testclient': return self.out(401, {'message': 'client id'})
        if path == '/helix/users': return self.out(200, {'data': [{'id': '42', 'login': ME, 'display_name': '바나나유저'}]})
        n, at = int(q.get('first', 20)), int(q.get('after') or 0)
        def page(all_, extra=0):
            got = all_[max(0, at - extra):at + n]  # (extra: entries that moved down a page meanwhile come twice)
            self.out(200, {'data': got, 'pagination': {'cursor': str(at + n)} if at + n < len(all_) else {}})
        if path == '/helix/streams/followed':
            S['looks'] = S.get('looks', 0) + 1
            on = lambda i, name, since: dict(stream(i, 'ko'), user_id='777', user_login=name, user_name=name, started_at=since)
            real = [on(5, sys.argv[3], '2026-12-23T01:00:00Z')] if len(sys.argv) > 3 else []
            if len(sys.argv) > 5 and S['looks'] >= 4: real.append(on(6, sys.argv[5], '2026-12-23T11:00:00Z'))
            return page(real + [stream(i, 'ko') for i in range(900, 912)]) if q.get('user_id') == '42' else self.out(401, {})
        if path == '/helix/streams': return page([stream(i, q.get('language', ''), 'Mock Game ' + q.get('game_id', '')) for i in range(1, 131)], 3 if at else 0)
        if path == '/helix/games/top': return page([{'id': str(i), 'name': f'Mock Game {i}', 'box_art_url': 'https://static-cdn.jtvnw.net/ttv-boxart/509658-{width}x{height}.jpg'} for i in range(1, 251)])
        if path == '/helix/search/channels':
            hits = [{'id': '12826', 'broadcaster_login': 'twitch', 'display_name': 'Twitch', 'is_live': False, 'title': 'old', 'game_name': 'x', 'thumbnail_url': ''}]
            hits += [{'id': str(i), 'broadcaster_login': f'found_{i}', 'display_name': f'{q["query"]} {i}', 'is_live': i % 2 == 1, 'title': '찾은 방송', 'game_name': 'Just Chatting', 'thumbnail_url': ''} for i in range(5)]
            return page([h for h in hits if h['is_live'] or q.get('live_only') != 'true'])
        self.out(404, {})

print('mock ready', flush=True)
ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1])), H).serve_forever()

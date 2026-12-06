"""SDK-V1-ABTOOL-R4 (D16/D19/D28/D32/D34/D38/Q5) - prova A/B "sem mods = jogo original", versao 2.2 do ab_runner.

Base: SDK-V1-ABTOOL-R2 (v2.1, 88ae0a23), que ja trazia A1-A7, D16 e D19. A R3 corrige o PARECER-ABTOOL-R2 e os
achados do QA-SDK-V1-UPSTREAM6:
  R1 (D28): a linha 'Link-Span: motor ...' e exigida por execucao, pelo log dela (is_linkspan), nunca pela letra do
     lado. upstream x upstream e Link-Span x Link-Span podem dar PASS.
  R2: o run.json grava o SHA-256 de cada .o2r (oot.o2r, soh.o2r, mods/*.o2r). No compare, oot.o2r diferente dentro
     de um lado reprova (lado); diferente entre os lados = REVIEW. Execucao antiga sem o campo: calculado da copia rt.
  R3 (D32): minimo de 6 execucoes por lado no A/B. --controle-aa (D34) aceita 4 por lado, so com o mesmo exe e o
     mesmo oot.o2r nos dois lados: e o A/A de controle (up6-1..6 x up6-7..10).
  Q1 (D34): o run.json grava boot_id e plan_sha256. O compare recusa (codigo 3) boots ou planos misturados.
     Execucao antiga sem o campo: boot inferido do plano gravado (boot = v2 file select; boot_warp = v1 warp point).
  Q2: atores comparados por contagem (multiconjunto); o relatorio lista o que sobra de cada lado, com a contagem.
  Q3: atores da cena contados a partir da entrada na cena nova (init do Player, actorId 0, e do que ele cria no
     proprio init), nao do comando 'entrance'. O run 2.2 grava o corte; nas execucoes antigas o compare refaz o
     corte com os tempos do sail-events.jsonl.
  D32: diferenca de pixel so com delta 1 = REVIEW (2); delta >= 2, save, log, transicao ou motor = FAIL (1).

Uso (cada 'run' inicia e fecha um soh.exe; nao rodar com outro soh.exe aberto):
  python -I ab_runner.py run --runtime <runtime> --out <OUT>\\up-a1 [--add-mod <pacote.shipmod>]
  python -I ab_runner.py compare --a <A1> .. <A6> --b <B1> .. <B6> [--manual ...] --out cmp.json
  python -I ab_runner.py compare --controle-aa --a <up6-1> .. <up6-6> --b <up6-7> .. <up6-10> --out aa.json
  python -I ab_runner.py selftest      (protocolo Sail com jogo falso, PNG, guarda de cena; nao inicia o jogo)

O runtime de origem nunca e alterado: cada run copia o runtime para <out>\\rt e so mexe na copia.
"""
from collections import Counter
import argparse, hashlib, json, math, os, re, shutil, socket, struct, subprocess, sys, threading, time, zlib
from array import array
from pathlib import Path

VERSION = '2.2'
PLAN_DEFAULT = Path(__file__).with_name('plan.json')
SAIL_PORT = 43384
LOG_NAME = Path('logs') / 'Ship of Harkinian.log'
SCENE_RE = re.compile(r'Scene Init - sceneNum: 0x([0-9a-fA-F]+), entranceIndex: 0x([0-9a-fA-F]+)')
ENGINE_RE = re.compile(r'Link-Span: motor (alargado|do upstream)')
LINKSPAN_LOG_RE = re.compile(r'(?:Link-Span:|ShipLua\b)')
SAVE_IGNORE_DEFAULT = ('sections/sohStats/data/fileCreatedAt',)

MIN_RUNS_PER_SIDE = 6            # D32: gate do A/B
MIN_RUNS_CONTROL_AA = 4          # D16/D34: A/A de controle (mesmo exe e oot.o2r nos dois lados)
PLAYER_ACTOR_ID = 0              # Q3: o init do Player marca a entrada na cena nova
PLAYER_CHILD_WINDOW_S = 0.005    # Q3: o que o Player cria no proprio init (Navi) chega junto, antes dele
MIN_SCENE_COVERAGE = 0.01
MIN_COVERED_SCENES_NUM = 6
MIN_COVERED_SCENES_DEN = 8

EXIT_PASS = 0
EXIT_FAIL = 1
EXIT_REVIEW = 2
EXIT_ERROR = 3


class UsageError(Exception):
    """Erro de uso da CLI ou de leitura de entrada (codigo de saida 3)."""


class ABArgumentParser(argparse.ArgumentParser):
    """ArgumentParser que sai com EXIT_ERROR (3) para nao colidir com REVIEW/INCONCLUSIVO (2)."""

    def error(self, message):
        self.print_usage(sys.stderr)
        self.exit(EXIT_ERROR, f'{self.prog}: error: {message}\n')


# ---------------------------------------------------------------- Sail (o jogo e o cliente TCP; JSON + '\0')
class Sail:
    def __init__(self, port=SAIL_PORT, events_path=None):
        self.ls = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if hasattr(socket, 'SO_EXCLUSIVEADDRUSE'):
            self.ls.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        self.ls.bind(('127.0.0.1', port))
        self.ls.listen(1)
        self.port = self.ls.getsockname()[1]
        self.conn = None
        self.events = []            # (t, payload) de tudo que o jogo manda
        self.cv = threading.Condition()
        self.seq = 1000
        self.events_file = open(events_path, 'a', encoding='utf-8') if events_path else None

    def accept(self, timeout):
        self.ls.settimeout(timeout)
        self.conn, _ = self.ls.accept()
        self.conn.settimeout(None)
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        buf = bytearray()
        while True:
            try:
                data = self.conn.recv(65536)
            except OSError:
                data = b''
            if not data:
                with self.cv:
                    self.events.append((time.monotonic(), {'type': '_disconnected'}))
                    self.cv.notify_all()
                return
            buf.extend(data)
            while b'\0' in buf:
                line, _, rest = bytes(buf).partition(b'\0')
                buf = bytearray(rest)
                try:
                    msg = json.loads(line)
                except ValueError:
                    msg = {'type': '_invalid', 'raw': line[:200].decode('utf-8', 'replace')}
                with self.cv:
                    self.events.append((time.monotonic(), msg))
                    if self.events_file:
                        self.events_file.write(json.dumps({'t': round(time.monotonic(), 4), 'msg': msg}) + '\n')
                        self.events_file.flush()
                    self.cv.notify_all()

    def command(self, text, timeout=10.0):
        self.seq += 1
        rid = self.seq
        self.conn.sendall(json.dumps({'id': rid, 'type': 'command', 'command': text}).encode() + b'\0')
        r = self.wait(lambda m: m.get('type') == 'result' and m.get('id') == rid, timeout)
        if r is None:
            raise TimeoutError(f'Sail sem resposta: {text}')
        if r.get('status') != 'success':
            raise RuntimeError(f'Sail recusou "{text}": {r.get("status")}')
        return r

    def mark(self):
        with self.cv:
            return len(self.events)

    def since(self, idx):
        with self.cv:
            return [m for _, m in self.events[idx:]]

    def since_t(self, idx):
        with self.cv:
            return list(self.events[idx:])

    def seen(self, pred, start=0):
        with self.cv:
            return any(pred(m) for _, m in self.events[start:])

    def wait(self, pred, timeout, start=0):
        end = time.monotonic() + timeout
        with self.cv:
            while True:
                for _, m in self.events[start:]:
                    if pred(m):
                        return m
                left = end - time.monotonic()
                if left <= 0:
                    return None
                self.cv.wait(left)

    def close(self):
        for s in (self.conn, self.ls):
            try:
                s and s.close()
            except OSError:
                pass
        if self.events_file:
            self.events_file.close()
            self.events_file = None


def hook(name, **kw):
    return lambda m: m.get('type') == 'hook' and m.get('hook', {}).get('type') == name and \
        all(m['hook'].get(k) == v for k, v in kw.items())


# ---------------------------------------------------------------- log do jogo (spdlog flush_on info)
class LogTail:
    """Le o log do jogo enquanto ele escreve (abertura compartilhada; so linhas completas)."""

    def __init__(self, path):
        self.path = Path(path)
        self.pos = 0
        self.rest = b''
        self.lines = []

    def poll(self):
        try:
            with open(self.path, 'rb') as f:
                f.seek(self.pos)
                data = f.read()
        except OSError:
            return []
        self.pos += len(data)
        data = self.rest + data
        *full, self.rest = data.split(b'\n')
        new = [l.decode('utf-8', 'replace').rstrip('\r') for l in full]
        self.lines.extend(new)
        return new

    def scene_inits(self):
        return scene_inits(self.lines)


def scene_inits(lines):
    out = []
    for l in lines:
        m = SCENE_RE.search(l)
        if m:
            out.append((int(m.group(1), 16), int(m.group(2), 16)))
    return out


class SceneGuard:
    """'entrance' so dentro de uma cena. Fora dela o EntranceHandler usa gPlayState nulo e derruba o jogo."""

    def __init__(self):
        self.in_scene = False
        self.why = 'jogo ainda no boot/file select'
        self.sent = []

    def enter(self, why):
        self.in_scene, self.why = True, why

    def leave(self, why):
        self.in_scene, self.why = False, why

    def entrance(self, sail, hexid):
        if not self.in_scene:
            raise RuntimeError(f'entrance {hexid} recusado: fora de cena ({self.why})')
        self.sent.append(hexid)
        self.leave(f'transicao para {hexid} ainda nao confirmada')
        return sail.command(f'entrance {hexid}')


def wait_scene_init(tail, proc, scene, entrance, start_idx, timeout, step=0.1):
    """Espera a linha 'Scene Init' (scene, entrance) depois do indice start_idx. Devolve o indice ou None."""
    end = time.monotonic() + timeout
    while True:
        tail.poll()
        for i, si in enumerate(tail.scene_inits()):
            if i >= start_idx and si == (scene, entrance):
                return i
        if proc is not None and proc.poll() is not None:
            return None
        if time.monotonic() >= end:
            return None
        time.sleep(step)


# ---------------------------------------------------------------- captura e teclado (Windows, sem DLL no jogo)
if os.name == 'nt':
    import ctypes
    from ctypes import wintypes
    user32, gdi32, kernel32 = ctypes.windll.user32, ctypes.windll.gdi32, ctypes.windll.kernel32

    class BITMAPINFOHEADER(ctypes.Structure):
        _fields_ = [('biSize', wintypes.DWORD), ('biWidth', wintypes.LONG), ('biHeight', wintypes.LONG),
                    ('biPlanes', wintypes.WORD), ('biBitCount', wintypes.WORD), ('biCompression', wintypes.DWORD),
                    ('biSizeImage', wintypes.DWORD), ('biXPelsPerMeter', wintypes.LONG),
                    ('biYPelsPerMeter', wintypes.LONG), ('biClrUsed', wintypes.DWORD),
                    ('biClrImportant', wintypes.DWORD)]


def find_window(pid):
    found = []
    cb_t = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def cb(hwnd, _):
        p = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
            r = wintypes.RECT()
            user32.GetClientRect(hwnd, ctypes.byref(r))
            found.append((r.right * r.bottom, hwnd))
        return True
    user32.EnumWindows(cb_t(cb), 0)
    return max(found)[1] if found else None


def capture(hwnd):
    """Cliente da janela em BGRA (topo->base). PW_CLIENTONLY|PW_RENDERFULLCONTENT funciona com swapchain DX11."""
    r = wintypes.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(r))
    w, h = r.right, r.bottom
    hdc = user32.GetDC(hwnd)
    mdc = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mdc, bmp)
    ok = user32.PrintWindow(hwnd, mdc, 1 | 2)
    bi = BITMAPINFOHEADER(ctypes.sizeof(BITMAPINFOHEADER), w, -h, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.byref(bi), 0)
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mdc)
    user32.ReleaseDC(hwnd, hdc)
    if not ok:
        raise RuntimeError('PrintWindow falhou')
    return w, h, buf.raw


KEYS = {'X': (0x58, 0x2D), 'S': (0x53, 0x1F), 'SPACE': (0x20, 0x39)}   # X=A (KB45), S=stick baixo, SPACE=START


def press(hwnd, k, hold=0.15):
    vk, sc = KEYS[k]
    user32.PostMessageW(hwnd, 0x100, vk, 1 | (sc << 16))
    time.sleep(hold)
    user32.PostMessageW(hwnd, 0x101, vk, 1 | (sc << 16) | (1 << 30) | (1 << 31))


def system_locale():
    if os.name != 'nt':
        return None
    buf = ctypes.create_unicode_buffer(85)
    return buf.value if kernel32.GetUserDefaultLocaleName(buf, 85) else None


# ---------------------------------------------------------------- PNG (escrita RGB; leitura RGB/RGBA 8 bits)
def write_png(path, w, h, bgra):
    rgb = bytearray(w * h * 3)
    rgb[0::3], rgb[1::3], rgb[2::3] = bgra[2::4], bgra[1::4], bgra[0::4]
    write_png_rgb(path, w, h, bytes(rgb))


def write_png_rgb(path, w, h, rgb):
    rows = b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(rows, 6)) + chunk(b'IEND', b''))


def read_png(path):
    """Devolve (w, h, bgra). So PNG 8 bits, cor 2 (RGB) ou 6 (RGBA), sem entrelacamento (o que PrintWindow/QA grava)."""
    b = Path(path).read_bytes()
    if b[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError(f'{path}: nao e PNG')
    pos, idat, hdr = 8, bytearray(), None
    while pos < len(b):
        n, t = struct.unpack('>I4s', b[pos:pos + 8])
        d = b[pos + 8:pos + 8 + n]
        if t == b'IHDR':
            hdr = struct.unpack('>IIBBBBB', d)
        elif t == b'IDAT':
            idat += d
        elif t == b'IEND':
            break
        pos += 12 + n
    w, h, depth, ctype, _, _, interlace = hdr
    if depth != 8 or ctype not in (2, 6) or interlace:
        raise ValueError(f'{path}: PNG nao suportado (bits {depth}, cor {ctype}, entrelacado {interlace})')
    bpp = 3 if ctype == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = w * bpp
    prev = bytearray(stride)
    out = bytearray(w * h * 4)
    for y in range(h):
        f = raw[y * (stride + 1)]
        cur = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if f == 1:
            for i in range(bpp, stride):
                cur[i] = (cur[i] + cur[i - bpp]) & 255
        elif f == 2:
            for i in range(stride):
                cur[i] = (cur[i] + prev[i]) & 255
        elif f == 3:
            for i in range(stride):
                cur[i] = (cur[i] + ((cur[i - bpp] if i >= bpp else 0) + prev[i]) // 2) & 255
        elif f == 4:
            for i in range(stride):
                a = cur[i - bpp] if i >= bpp else 0
                c = prev[i - bpp] if i >= bpp else 0
                p = a + prev[i] - c
                pa, pb, pc = abs(p - a), abs(p - prev[i]), abs(p - c)
                cur[i] = (cur[i] + (a if pa <= pb and pa <= pc else prev[i] if pb <= pc else c)) & 255
        elif f != 0:
            raise ValueError(f'{path}: filtro PNG {f} invalido')
        o = y * w * 4
        out[o + 0:o + w * 4:4] = cur[2::bpp]
        out[o + 1:o + w * 4:4] = cur[1::bpp]
        out[o + 2:o + w * 4:4] = cur[0::bpp]
        out[o + 3:o + w * 4:4] = cur[3::bpp] if bpp == 4 else b'\xff' * w
        prev = cur
    return w, h, bytes(out)


# ---------------------------------------------------------------- utilidades
def sha(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def tree_hashes(root, sub):
    d = Path(root) / sub
    return {str(p.relative_to(root)).replace('\\', '/'): sha(p) for p in sorted(d.rglob('*')) if p.is_file()} \
        if d.exists() else {}


def patch_config(cfg_path, plan):
    """So na copia: Sail ligado, boot no file select com DebugEnabled (slot 1 vazio => arquivo novo + Map Select)."""
    data = json.loads(cfg_path.read_text(encoding='utf-8-sig')) if cfg_path.exists() else {}
    cv = data.setdefault('CVars', {})
    cv.setdefault('gRemote', {})['Sail'] = {'Enabled': 1, 'Host': '127.0.0.1', 'Port': SAIL_PORT}
    cv.setdefault('gSettings', {})['BootSequence'] = 2                 # BOOTSEQUENCE_FILESELECT
    cv.setdefault('gDeveloperTools', {})['DebugEnabled'] = 1           # slot 1 -> Sram_InitDebugSave + Map Select
    data.pop('WarpPoints', None)
    cfg_path.write_text(json.dumps(data, indent=4), encoding='utf-8')


LOG_TS = re.compile(r'^\[[^\]]*\]\s*(\[[^\]]*\]\s*)?')


def norm_line(line):
    line = LOG_TS.sub('', line).strip()
    return re.sub(r'0x[0-9a-fA-F]{6,}', '0x?', line)


def log_summary(lines):
    norm = [norm_line(l) for l in lines]
    return dict(lines=len(lines), errors=[l for l in norm if re.search(r'\b(error|critical)\b', l, re.I)][:200],
                engine=[l for l in norm if ENGINE_RE.search(l)],
                is_linkspan=any(LINKSPAN_LOG_RE.search(l) for l in norm),
                crash=[l for l in norm if 'CrashHandler' in l][:50],
                scene_inits=scene_inits(lines))


def list_valid_mods(mods_dir):
    """A6: so conta como mod pacote .shipmod ou pasta com manifest.toml (nao qualquer arquivo em rt\\mods)."""
    d = Path(mods_dir)
    if not d.exists() or not d.is_dir():
        return []
    out = []
    for p in sorted(d.iterdir(), key=lambda x: x.name):
        if p.is_file() and p.name.lower().endswith('.shipmod'):
            out.append(p.name)
        elif p.is_dir() and (p / 'manifest.toml').is_file():
            out.append(p.name)
    return out


def canon_sha(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, separators=(',', ':')).encode('utf-8')).hexdigest()


def plan_identity(plan):
    """Q1/D34: (boot_id, plan_sha256). plan_sha256 = SHA do plano sem o _doc. boot_id = tipo de boot + SHA do bloco de
    boot: 'v2-fileselect' (plan.boot, runner 2.x) ou 'v1-warppoint' (plan.boot_warp, runner 8fadd545 / wrapper do
    QA). Sem plano, ou sem bloco de boot reconhecivel, boot_id = None."""
    if not isinstance(plan, dict):
        return None, None
    body = {k: v for k, v in plan.items() if k != '_doc'}
    if isinstance(plan.get('boot'), dict):
        boot = 'v2-fileselect:' + canon_sha(plan['boot'])[:16]
    elif isinstance(plan.get('boot_warp'), dict):
        boot = 'v1-warppoint:' + canon_sha(plan['boot_warp'])[:16]
    else:
        boot = None
    return boot, canon_sha(body)


def o2r_hashes(rt):
    """R2: SHA-256 de cada .o2r do runtime (oot.o2r, soh.o2r, ...) e de mods\\*.o2r, por caminho relativo."""
    rt = Path(rt)
    files = sorted(rt.glob('*.o2r')) + (sorted((rt / 'mods').glob('*.o2r')) if (rt / 'mods').is_dir() else [])
    return {f.relative_to(rt).as_posix(): sha(f) for f in files if f.is_file()}


def split_scene_actors(acts):
    """Q3: acts = [(t, actorId, params)] dos OnActorInit desde o comando 'entrance'. A cena nova comeca no init do
    Player (actorId 0), o primeiro ator que o jogo cria em cada cena. O que o Player cria no proprio init (Navi,
    actorId 24) termina o init antes dele e chega no mesmo instante: entra junto se chegou ate PLAYER_CHILD_WINDOW_S
    antes do Player. O que chega antes disso ainda e da cena anterior (em up6-9, 8 En_Ishi 0x14E chegaram 53 ms antes
    do Player de Kokiri). Devolve (indice do 1o ator da cena nova, achou_player). Sem Player, nao corta."""
    k = next((i for i, e in enumerate(acts) if e[1] == PLAYER_ACTOR_ID), None)
    if k is None:
        return 0, False
    t0 = acts[k][0]
    while k > 0 and acts[k - 1][0] >= t0 - PLAYER_CHILD_WINDOW_S:
        k -= 1
    return k, True


# ---------------------------------------------------------------- run
def boot_to_scene(sail, proc, tail, plan, out, rec, guard):
    """Arquivo novo no slot 1 por teclado (PostMessage, igual nos dois exes) e A no Map Select."""
    b = plan['boot']
    t0 = time.monotonic()
    hwnd = None
    while hwnd is None and time.monotonic() - t0 < b['window_timeout_s']:
        hwnd = find_window(proc.pid)
        time.sleep(0.5)
    if hwnd is None:
        raise TimeoutError('janela do jogo nao apareceu')
    lit = 0                                         # file select visivel: 2 leituras seguidas com quadro nao preto
    while lit < 2 and time.monotonic() - t0 < b['window_timeout_s']:
        try:
            _, _, px = capture(hwnd)
            lit = lit + 1 if sum(px[::4096]) / max(1, len(px[::4096])) > 20 else 0
        except Exception:
            lit = 0
        time.sleep(0.5)
    rec['boot']['fileselect_seen_at_s'] = round(time.monotonic() - t0, 2)
    time.sleep(b['fileselect_settle_s'])
    snaps = out / 'boot-input'
    snaps.mkdir(exist_ok=True)
    loaded = hook('OnLoadGame', fileNum=b['file_num'])
    for i, (wait, k) in enumerate(b['create_file_keys']):
        time.sleep(wait)
        if sail.seen(loaded):
            break
        press(hwnd, k)
        rec['boot']['presses'].append([round(time.monotonic() - t0, 2), k])
        time.sleep(0.4)
        try:
            write_png(snaps / f'{i + 1:02d}-{k}.png', *capture(hwnd))
        except Exception as e:                      # captura so diagnostica
            rec['boot']['capture_errors'].append(repr(e))
    if not sail.wait(loaded, b['load_timeout_s']):
        raise TimeoutError(f"OnLoadGame fileNum={b['file_num']} nao chegou (arquivo novo no slot 1)")
    rec['boot']['loaded_at_s'] = round(time.monotonic() - t0, 2)
    time.sleep(b['mapselect_settle_s'])
    write_png(snaps / 'mapselect-antes.png', *capture(hwnd))
    mark = sail.mark()
    press(hwnd, b['mapselect_key'])
    rec['boot']['presses'].append([round(time.monotonic() - t0, 2), b['mapselect_key']])
    # Dentro de cena = Scene Init no log (ou OnTransitionEnd do Sail) depois do A no Map Select.
    end = time.monotonic() + b['first_scene_timeout_s']
    while time.monotonic() < end and proc.poll() is None:
        tail.poll()
        if tail.scene_inits() or sail.seen(hook('OnTransitionEnd'), mark):
            break
        time.sleep(0.2)
    inits = tail.scene_inits()
    if not inits:
        raise TimeoutError('Map Select nao levou a uma cena (sem Scene Init no log)')
    rec['boot']['scene_inits'] = len(inits)
    rec['boot']['boot_scene'] = list(inits[-1])
    guard.enter('cena do Map Select')
    time.sleep(b['first_scene_settle_s'])
    write_png(snaps / 'mapselect-depois.png', *capture(hwnd))
    return hwnd


def run(a):
    plan = json.loads(Path(a.plan).read_text(encoding='utf-8'))
    out = Path(a.out).resolve()             # caminho real: o host recusa DLL de mod sob juncao (reparse point)
    if out.exists():
        raise UsageError(f'saida ja existe: {out}')
    rt = out / 'rt'
    shutil.copytree(a.runtime, rt, symlinks=True)
    if a.add_mod:
        (rt / 'mods').mkdir(exist_ok=True)
        shutil.copy2(a.add_mod, rt / 'mods' / Path(a.add_mod).name)
    if (rt / 'logs').exists():
        shutil.rmtree(rt / 'logs')                                  # copia propria; log limpo por run
    moved = out / 'boot-moved'                                       # slot 1 vazio: o file1.sav sai da COPIA
    for name in plan['boot']['clear_save_files']:
        f = rt / 'Save' / name
        if f.exists():
            moved.mkdir(parents=True, exist_ok=True)
            f.replace(moved / name)
    patch_config(rt / 'shipofharkinian.json', plan)
    (out / 'shots').mkdir(parents=True)
    rec = dict(tool=f'ab_runner {VERSION}', runtime=str(Path(a.runtime).resolve()), out=str(out),
               exe_sha256=sha(rt / 'soh.exe'), add_mod=a.add_mod,
               add_mod_sha256=sha(a.add_mod) if a.add_mod else None,
               mods=list_valid_mods(rt / 'mods'), o2r=o2r_hashes(rt),
               boot_id=plan_identity(plan)[0], plan_sha256=plan_identity(plan)[1],
               clock_anchor=dict(wall=time.time(), monotonic=time.monotonic()),
               system_locale=system_locale(), save_before=tree_hashes(rt, 'Save'), plan=plan,
               boot=dict(presses=[], capture_errors=[]), scenes=[], aborted=None)
    sail = Sail(events_path=out / 'sail-events.jsonl')
    tail = LogTail(rt / LOG_NAME)
    guard = SceneGuard()
    proc = subprocess.Popen([str(rt / 'soh.exe')], cwd=str(rt))
    try:
        sail.accept(plan['connect_timeout_s'])
        hwnd = boot_to_scene(sail, proc, tail, plan, out, rec, guard)
        for sc in plan['scenes']:
            if not guard.in_scene:
                rec['scenes'].append(dict(id=sc['id'], entrance=sc['entrance'], scene=sc['scene'], skipped=guard.why))
                print(f"[{sc['id']}] PULADA: {guard.why}", flush=True)
                continue
            m = sail.mark()
            n_inits = len(tail.scene_inits())
            t0 = time.monotonic()
            for c in sc.get('pre_commands', []):
                sail.command(c)
            guard.entrance(sail, sc['entrance'])
            idx = wait_scene_init(tail, proc, sc['scene'], int(sc['entrance'], 16), n_inits,
                                  plan['transition_timeout_s'])
            if idx is not None:
                guard.enter(f"cena {sc['scene']} confirmada no log")
            elif proc.poll() is not None:
                guard.leave(f'o jogo fechou (codigo {proc.returncode})')
            else:
                guard.leave(f"transicao para {sc['entrance']} sem Scene Init em {plan['transition_timeout_s']} s")
            t_scene = time.monotonic() - t0
            if proc.poll() is None:
                time.sleep(sc.get('settle_s', plan['settle_s']))
                for c in sc.get('post_commands', []):
                    sail.command(c)
                    time.sleep(plan['command_gap_s'])
            evt = sail.since_t(m)
            ev = [e for _, e in evt]
            acts = [(t, e['hook']['actorId'], e['hook']['params']) for t, e in evt
                    if e.get('hook', {}).get('type') == 'OnActorInit']
            k0, found = split_scene_actors(acts)               # Q3: atores a partir da entrada na cena nova
            item = dict(id=sc['id'], entrance=sc['entrance'], scene=sc['scene'], transition_ok=idx is not None,
                        transition_log_index=idx, transition_s=round(t_scene, 3),
                        elapsed_s=round(time.monotonic() - t0, 3),
                        actors=[[a, q] for _, a, q in acts[k0:]],
                        actors_entry=dict(rule='player', player_found=found, dropped=k0, source='run 2.2'),
                        actors_since_command=[[a, q] for _, a, q in acts],
                        actors_t=[round(x[0], 4) for x in acts],
                        hooks=[e['hook'] for e in ev if e.get('type') == 'hook' and
                               e['hook'].get('type') != 'OnActorInit'])
            if proc.poll() is None:
                w, h, px = capture(hwnd)
                (out / 'shots' / f"{sc['id']}.bgra").write_bytes(px)
                write_png(out / 'shots' / f"{sc['id']}.png", w, h, px)
                item.update(size=[w, h], frame_sha256=hashlib.sha256(px).hexdigest())
            rec['scenes'].append(item)
            print(f"[{sc['id']}] transicao={'ok' if idx is not None else 'FALHOU'} "
                  f"atores={len(item['actors'])}", flush=True)
    except Exception as e:
        rec['aborted'] = repr(e)
        print(f'ABORTADO: {e!r}', flush=True)
    finally:
        sail.close()
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(15)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(15)
    rec['exit_code'] = proc.returncode
    rec['entrances_sent'] = guard.sent
    rec['save_after'] = tree_hashes(rt, 'Save')
    tail.poll()
    rec['log'] = log_summary(tail.lines)
    (out / 'run.json').write_text(json.dumps(rec, indent=1), encoding='utf-8')
    print(f'{"ok" if not rec["aborted"] else "ABORTADO"} -> {out / "run.json"}')
    return EXIT_PASS if not rec['aborted'] else EXIT_ERROR


# ---------------------------------------------------------------- compare
def load_run(p):
    """Le run.json desta versao ou do runner 8fadd545 + wrapper do QA (mesmo formato de pastas).
    Sem run.json a execucao nao tem como ser conferida: erro de captura (codigo 3), nunca execucao ignorada."""
    p = Path(p)
    rj = p / 'run.json'
    if not rj.is_file():
        raise UsageError(f'execucao sem run.json (captura incompleta ou abortada antes de gravar): {p}')
    try:
        r = json.loads(rj.read_text(encoding='utf-8'))
    except ValueError as e:
        raise UsageError(f'run.json invalido em {p}: {e}')
    logf = p / 'rt' / LOG_NAME
    lines = logf.read_text(encoding='utf-8', errors='replace').splitlines() if logf.exists() else []
    r['_log'] = log_summary(lines)
    r['_log_found'] = logf.exists()
    r['_dir'] = p
    r['_name'] = p.name
    r['_boot_inits'] = r.get('boot', {}).get('scene_inits', 1)      # wrapper do QA: 1 Scene Init antes do roteiro
    # A6: o que conta como mod e recalculado da copia rt\mods (pacote .shipmod ou pasta com manifest.toml).
    # Sem a copia, so os nomes .shipmod do run.json contam (pasta sem como conferir o manifesto nao conta).
    md = p / 'rt' / 'mods'
    r['_mods_listed'] = list(r.get('mods', []))
    r['mods'] = list_valid_mods(md) if md.is_dir() else \
        sorted(m for m in r.get('mods', []) if str(m).lower().endswith('.shipmod'))
    # Q1: boot_id/plan_sha256 gravados (2.2) ou inferidos do plano gravado (execucoes antigas)
    inf_boot, inf_plan = plan_identity(r.get('plan'))
    r['_boot_id'] = r.get('boot_id') or inf_boot
    r['_plan_sha'] = r.get('plan_sha256') or inf_plan
    r['_boot_source'] = 'run.json' if r.get('boot_id') else 'inferido do plano gravado' if inf_boot else 'ausente'
    # R2: SHA dos .o2r gravados (2.2) ou calculados da copia rt (execucoes antigas)
    if isinstance(r.get('o2r'), dict):
        r['_o2r'], r['_o2r_source'] = r['o2r'], 'run.json'
    elif (p / 'rt').is_dir():
        r['_o2r'], r['_o2r_source'] = o2r_hashes(p / 'rt'), 'calculado da copia rt'
    else:
        r['_o2r'], r['_o2r_source'] = {}, 'ausente'
    r['_actors_source'] = rescope_actors(r, p)
    return r


def rescope_actors(r, p):
    """Q3 nas execucoes gravadas antes da 2.2 (sem actors_entry): cada cena do run.json e uma fatia contigua dos
    OnActorInit do sail-events.jsonl (mesma ordem, mesmo leitor). Acha a fatia, pega os tempos e corta no Player
    (split_scene_actors). O que sai da cena fica em actors_dropped."""
    scenes = r.get('scenes', [])
    if all('actors_entry' in s for s in scenes):
        return 'run.json (corte do run 2.2)'
    f = p / 'sail-events.jsonl'
    if not f.is_file():
        return 'run.json sem tempos (contado desde o comando)'
    acts = []
    for line in f.read_text(encoding='utf-8', errors='replace').splitlines():
        try:
            e = json.loads(line)
        except ValueError:
            continue
        h = (e.get('msg') or {}).get('hook') or {}
        if h.get('type') == 'OnActorInit':
            acts.append((float(e.get('t', 0.0)), h.get('actorId'), h.get('params')))
    keys = [[a, q] for _, a, q in acts]
    pos, slices = 0, []
    for s in scenes:
        want = [list(x) for x in s.get('actors', [])]
        n = len(want)
        hit = pos if not n else next((i for i in range(pos, len(keys) - n + 1) if keys[i:i + n] == want), None)
        if hit is None:
            return 'run.json (sail-events.jsonl nao alinha; contado desde o comando)'
        slices.append((s, hit, n))
        pos = hit + n
    for s, hit, n in slices:
        if 'actors_entry' in s:
            continue
        k0, found = split_scene_actors(acts[hit:hit + n])
        s['actors_entry'] = dict(rule='player', player_found=found, dropped=k0, source='sail-events.jsonl')
        s['actors_dropped'] = s.get('actors', [])[:k0]
        s['actors'] = s.get('actors', [])[k0:]
    return 'sail-events.jsonl (corte no Player)'


def transitions(r):
    """Cada cena do roteiro precisa de um Scene Init (scene, entrance) no log, em ordem, depois do boot."""
    inits = r['_log']['scene_inits']
    pos, out = r['_boot_inits'], []
    for s in r['scenes']:
        exp = (s['scene'], int(s['entrance'], 16))
        hit = next((i for i in range(pos, len(inits)) if inits[i] == exp), None)
        out.append(hit is not None and not s.get('skipped'))
        if hit is not None:
            pos = hit + 1
    return out


def load_frame(run, sid):
    f = run['_dir'] / 'shots' / f'{sid}.bgra'
    return f.read_bytes() if f.exists() else None


def frame_stats(a_frames, b_frames, w=None):
    """D16: pixel estavel num lado = igual (RGB) em TODAS as execucoes daquele lado. Cobertura = fracao de pixels
    estaveis nos dois lados (intersecao). Diferenca A!=B so conta nos pixels estaveis dos dois lados; tolerancia 0.
    Com 1 quadro por lado (captura manual) todo pixel e estavel e diff_stable = diferenca bruta."""
    M = 0xFFFFFF
    A = [[v & M for v in array('I', f)] for f in a_frames]
    B = [[v & M for v in array('I', f)] for f in b_frames]
    n = len(A[0])
    na, nb = len(A), len(B)
    stable = diff_raw = diff = one_ch_d1 = 0
    stable_a = stable_b = 0
    hist = {}
    x0 = y0 = 1 << 30
    x1 = y1 = -1
    for i, (ta, tb) in enumerate(zip(zip(*A), zip(*B))):
        p, r = ta[0], tb[0]
        if p != r:
            diff_raw += 1
        sa = ta.count(p) == na
        sb = tb.count(r) == nb
        stable_a += sa
        stable_b += sb
        if not (sa and sb):
            continue
        stable += 1
        if p == r:
            continue
        diff += 1
        ds = (abs((p & 255) - (r & 255)), abs(((p >> 8) & 255) - ((r >> 8) & 255)), abs((p >> 16) - (r >> 16)))
        d = max(ds)
        hist[d] = hist.get(d, 0) + 1
        one_ch_d1 += d == 1 and sum(1 for c in ds if c) == 1
        if w:
            x, y = i % w, i // w
            x0, y0, x1, y1 = min(x0, x), min(y0, y), max(x1, x), max(y1, y)
    return dict(pixels=n, runs=[na, nb], pixels_diff_raw=diff_raw,
                stable_a=stable_a, stable_b=stable_b, stable=stable,
                stable_fraction=round(stable / n, 6) if n else 0.0, diff_stable=diff, diff_stable_one_channel_d1=one_ch_d1,
                delta_hist={str(k): hist[k] for k in sorted(hist)}, bbox=[x0, y0, x1, y1] if diff and w else None)


def frame_verdict(st):
    """D19, eixo pixel por cena:
    DIFF: cobertura >= 1% e alguma diferenca em pixel estavel dos dois lados (tolerancia 0) -> FAIL.
    INCONCLUSIVO: cobertura < 1% (so no eixo pixel; nao reprova, nao conta para o minimo de cenas cobertas).
    PASS: cobertura >= 1% e zero diferenca nos pixels estaveis."""
    if st['stable_fraction'] < MIN_SCENE_COVERAGE:
        return 'INCONCLUSIVO'
    return 'DIFF' if st['diff_stable'] > 0 else 'PASS'


def min_covered_scenes(n_scenes):
    """>= 6 de 8 cenas com cobertura >= 1% (D19); para outro numero de cenas, a mesma proporcao, arredondada para cima."""
    return math.ceil(n_scenes * MIN_COVERED_SCENES_NUM / MIN_COVERED_SCENES_DEN)


def json_diff(x, y, path='', ignore=(), out=None):
    """Diferencas entre dois JSON. tipo = mesmo valor numerico com tipo diferente (ex.: -1840 x -1840.0)."""
    out = [] if out is None else out
    if path.lstrip('/') in ignore:
        return out
    if isinstance(x, dict) and isinstance(y, dict):
        for k in sorted(set(x) | set(y), key=str):
            p = f'{path}/{k}'
            if k not in x or k not in y:
                if p.lstrip('/') not in ignore:
                    out.append(dict(path=p.lstrip('/'), kind='so_em_a' if k in x else 'so_em_b',
                                    a=x.get(k), b=y.get(k)))
            else:
                json_diff(x[k], y[k], p, ignore, out)
    elif isinstance(x, list) and isinstance(y, list):
        if len(x) != len(y):
            out.append(dict(path=path.lstrip('/'), kind='tamanho', a=len(x), b=len(y)))
        for i, (u, v) in enumerate(zip(x, y)):
            json_diff(u, v, f'{path}/{i}', ignore, out)
    elif type(x) is not type(y) or x != y:
        num = (int, float)
        same = isinstance(x, num) and isinstance(y, num) and not isinstance(x, bool) and not isinstance(y, bool) \
            and x == y
        out.append(dict(path=path.lstrip('/'), kind='tipo' if same else 'valor', a=x, b=y))
    return out


def save_diff(da, db, ignore):
    """Compara os arquivos de Save/ dos dois lados: JSON campo a campo, binario por SHA."""
    fa = {p.name: p for p in sorted(Path(da).glob('*')) if p.is_file()} if Path(da).exists() else {}
    fb = {p.name: p for p in sorted(Path(db).glob('*')) if p.is_file()} if Path(db).exists() else {}
    files = {}
    for name in sorted(set(fa) | set(fb)):
        if name not in fa or name not in fb:
            files[name] = dict(status='so_em_a' if name in fa else 'so_em_b')
            continue
        ba, bb = fa[name].read_bytes(), fb[name].read_bytes()
        try:
            ja, jb = json.loads(ba), json.loads(bb)
        except ValueError:
            files[name] = dict(status='igual' if ba == bb else 'diferente_binario')
            continue
        d = json_diff(ja, jb, ignore=ignore)
        files[name] = dict(status='igual' if not d else 'diferente', bytes_equal=ba == bb, diffs=d[:200],
                           ndiffs=len(d))
    return files


def engine_check(r):
    """Motor por execucao:
    - lado sem mod (A6) nao pode logar 'motor alargado' (achado 2 do parecer upstream; Q5/D38: decide pelo modo de ENGINE_RE);
    - A5/R1 (D28): execucao Link-Span (log dela com linha 'Link-Span:'/'ShipLua') sem nenhuma linha de motor = achado.
      Decide pelo log de cada execucao, nunca pela letra do lado: o 9.3.0 nunca imprime a linha."""
    lines = r['_log']['engine']
    modes = []
    for l in lines:
        m = ENGINE_RE.search(l)
        if m is not None:
            modes.append('alargado' if m.group(1) == 'alargado' else 'upstream')
    mode = modes[-1] if modes else None
    linkspan = bool(r['_log'].get('is_linkspan'))
    why = []
    if not r.get('mods') and 'alargado' in modes:
        why.append('sem mod logou motor alargado')
    if linkspan and not modes:
        why.append('execucao Link-Span sem linha de motor no log')
    return dict(mods=r.get('mods', []), lines=lines, mode=mode, linkspan=linkspan, fail=bool(why), why=why)


def _uniq(vals):
    out = []
    for v in vals:
        if v not in out:
            out.append(v)
    return out


def compare_runs(a_runs, b_runs, manual=(), save_ignore=SAVE_IGNORE_DEFAULT, min_runs=None, control_aa=False):
    """A/B com N execucoes por lado (D32: N >= 6; A/A de controle, D34: N >= 4). Lado A = referencia (upstream, ou
    build sem mod no V1); lado B = build em teste. Toda execucao passa pelas mesmas checagens (A1)."""
    if min_runs is None:
        min_runs = MIN_RUNS_CONTROL_AA if control_aa else MIN_RUNS_PER_SIDE
    a_runs, b_runs = [Path(x) for x in a_runs], [Path(x) for x in b_runs]
    for side, lst in (('A', a_runs), ('B', b_runs)):
        if len(lst) < min_runs:
            rule = 'D16/D34 (A/A de controle)' if control_aa else 'D32'
            raise UsageError(f'{rule}: lado {side} tem {len(lst)} execucao(oes); minimo {min_runs} por lado')
    keys = [str(p.resolve()).lower() for p in a_runs + b_runs]
    dup = sorted({k for k in keys if keys.count(k) > 1})
    if dup:
        raise UsageError(f'execucao repetida na linha de comando: {dup}')
    RA, RB = [load_run(p) for p in a_runs], [load_run(p) for p in b_runs]
    for side, runs in (('a', RA), ('b', RB)):
        for k, r in enumerate(runs, 1):
            r['_key'] = f"{side}{k}:{r['_name']}"
    # Q1 (D34): todas as execucoes do mesmo boot e do mesmo plano; senao o compare nao compara a mesma coisa
    groups = {}
    for r in RA + RB:
        groups.setdefault((r['_boot_id'], r['_plan_sha']), []).append(f"{r['_key']} ({r['_boot_source']})")
    noboot = [k for (b, _), ks in groups.items() if b is None for k in ks]
    if noboot:
        raise UsageError('Q1: execucao sem plano/boot reconhecivel no run.json (nem boot_id, nem plan.boot, nem '
                         'plan.boot_warp); nao da para provar que usa o mesmo boot: ' + ', '.join(noboot))
    if len(groups) > 1:
        raise UsageError('Q1/D34: boots ou planos misturados; cada grupo abaixo usou outro boot/plano: ' +
                         ' | '.join(f"{b} plano {ps[:12]}: {', '.join(ks)}" for (b, ps), ks in groups.items()))
    if control_aa:
        for k, get in (('exe_sha256', lambda r: r.get('exe_sha256')), ('oot.o2r', lambda r: r['_o2r'].get('oot.o2r'))):
            vals = _uniq(get(r) for r in RA + RB)
            if len(vals) != 1 or vals[0] is None:
                raise UsageError(f'--controle-aa: o A/A de controle exige o mesmo {k} em todas as execucoes; achei {vals}')
    ref = RA[0]
    findings = []
    rep = dict(tool=f'ab_runner {VERSION} compare', criteria=dict(
        min_runs_per_side=min_runs, control_aa=control_aa, frame_tolerance=0, min_scene_coverage=MIN_SCENE_COVERAGE,
        min_covered_scenes=f'{MIN_COVERED_SCENES_NUM}/{MIN_COVERED_SCENES_DEN}',
        pixel_delta1_only='REVIEW (D32)', boot_id=RA[0]['_boot_id'], plan_sha256=RA[0]['_plan_sha']),
        a=[str(p) for p in a_runs], b=[str(p) for p in b_runs], runs={}, scenes=[])

    # ---- checagens por execucao (A1): exe, mods, aborted, log, crash, motor, transicao, cenas do roteiro
    plan_ids = [s['id'] for s in ref['scenes']]
    for side, runs in (('a', RA), ('b', RB)):
        for r in runs:
            tr = transitions(r)
            eng = engine_check(r)
            info = dict(side=side, dir=str(r['_dir']), exe_sha256=r.get('exe_sha256'), mods=r['mods'],
                        mods_listed=r['_mods_listed'], add_mod_sha256=r.get('add_mod_sha256'),
                        aborted=r.get('aborted'), log_found=r['_log_found'], log_lines=r['_log']['lines'],
                        errors=len(r['_log']['errors']), crash=r['_log']['crash'][:5], engine=eng,
                        transitions=tr, scene_ids=[s['id'] for s in r['scenes']], boot_id=r['_boot_id'],
                        boot_source=r['_boot_source'], o2r=r['_o2r'], o2r_source=r['_o2r_source'],
                        actors_source=r['_actors_source'],
                        actors_dropped={s['id']: s['actors_dropped'] for s in r['scenes'] if s.get('actors_dropped')})
            tag = r['_key']
            rep['runs'][tag] = info
            if r.get('aborted'):
                findings.append(dict(kind='run', severity='fail', run=tag, what='execucao abortada', why=r['aborted']))
            if not r['_log_found']:
                findings.append(dict(kind='log', severity='fail', run=tag, what='log do jogo ausente'))
            if r['_log']['crash']:
                findings.append(dict(kind='log', severity='fail', run=tag, what='CrashHandler', lines=r['_log']['crash'][:5]))
            if eng['fail']:
                findings.append(dict(kind='motor', severity='fail', run=tag, what='; '.join(eng['why']), lines=eng['lines']))
            if info['scene_ids'] != plan_ids:
                findings.append(dict(kind='cena', severity='fail', run=tag, what='roteiro de cenas diferente da 1a execucao A',
                                     a=plan_ids, b=info['scene_ids']))
            bad = [s['id'] for s, ok in zip(r['scenes'], tr) if not ok]
            if bad:
                findings.append(dict(kind='transicao', severity='fail', run=tag, scenes=bad,
                                     what='Scene Init ausente, fora de ordem ou cena pulada'))

    # ---- consistencia de lado (A1: execucao trocada de lado reprova)
    rep['sides'] = {}
    for side, runs in (('a', RA), ('b', RB)):
        prop = dict(exe_sha256=_uniq(r.get('exe_sha256') for r in runs), mods=_uniq(r['mods'] for r in runs),
                    add_mod_sha256=_uniq(r.get('add_mod_sha256') for r in runs),
                    engine_mode=_uniq(rep['runs'][r['_key']]['engine']['mode'] for r in runs),
                    linkspan=_uniq(bool(r['_log'].get('is_linkspan')) for r in runs),
                    oot_o2r=_uniq(r['_o2r'].get('oot.o2r') for r in runs),
                    soh_o2r=_uniq(r['_o2r'].get('soh.o2r') for r in runs))
        rep['sides'][side] = prop
        for k, v in prop.items():
            if len(v) > 1:
                findings.append(dict(kind='lado', severity='fail', side=side, what=f'{k} diferente entre as execucoes do '
                                     f'lado {side.upper()} (execucao trocada de lado ou runtime errado)', values=v))
    for k in ('exe_sha256',):
        common = set(map(str, rep['sides']['a'][k])) & set(map(str, rep['sides']['b'][k]))
        if common and (len(rep['sides']['a'][k]) > 1 or len(rep['sides']['b'][k]) > 1):
            findings.append(dict(kind='lado', severity='fail', what='o mesmo exe aparece nos dois lados', values=sorted(common)))
    # R2: oot.o2r (asset do jogo extraido da ROM) diferente entre os lados = REVIEW; o A/B deve usar o mesmo
    if rep['sides']['a']['oot_o2r'] != rep['sides']['b']['oot_o2r']:
        findings.append(dict(kind='o2r', severity='review', what='oot.o2r diferente entre os lados',
                             a=rep['sides']['a']['oot_o2r'], b=rep['sides']['b']['oot_o2r']))

    # ---- log: erro que aparece em alguma execucao B e em nenhuma A
    ea = set().union(*(set(r['_log']['errors']) for r in RA))
    eb = set().union(*(set(r['_log']['errors']) for r in RB))
    rep['log'] = dict(errors_only_in_b=sorted(eb - ea)[:50], errors_only_in_a=sorted(ea - eb)[:50])
    if rep['log']['errors_only_in_b']:
        findings.append(dict(kind='log', severity='fail', what='erro so em B', lines=rep['log']['errors_only_in_b'][:5]))

    # ---- save: toda execucao (A2..AN, B1..BN) contra A1
    rep['save'] = dict(ignored=list(save_ignore), reference=ref['_name'], runs={})
    for side, runs in (('a', RA[1:]), ('b', RB)):
        for r in runs:
            files = save_diff(ref['_dir'] / 'rt' / 'Save', r['_dir'] / 'rt' / 'Save', save_ignore)
            rep['save']['runs'][r['_key']] = files
            for name, f in files.items():
                if f['status'] != 'igual':
                    findings.append(dict(kind='save', severity='fail', run=r['_key'], file=name,
                                         what=f['status'], diffs=f.get('diffs', [])[:20]))

    # ---- por cena: atores e hooks (toda execucao contra A1) e quadro (D16/D19)
    for i, sid in enumerate(plan_ids):
        s0 = ref['scenes'][i]
        res = dict(id=sid)
        others = [(r['_key'], r) for r in RA[1:] + RB]
        c0 = Counter(map(tuple, s0.get('actors', [])))
        act_bad, hook_bad = [], []
        for tag, r in others:
            t = next((s for s in r['scenes'] if s['id'] == sid), None)
            if t is None:
                continue                                    # ja reprovado como roteiro diferente
            ct = Counter(map(tuple, t.get('actors', [])))
            if ct != c0:                                    # Q2: multiconjunto (contagem), nao conjunto
                act_bad.append(dict(run=tag, total=[sum(c0.values()), sum(ct.values())],
                                    only_ref=[dict(actor=list(k), n=v) for k, v in sorted((c0 - ct).items())][:50],
                                    only_run=[dict(actor=list(k), n=v) for k, v in sorted((ct - c0).items())][:50]))
            if t.get('hooks') != s0.get('hooks'):
                hook_bad.append(tag)
        res['actors'] = dict(reference=sum(c0.values()), differ=act_bad)
        res['hooks_differ'] = hook_bad
        if act_bad:
            findings.append(dict(kind='atores', severity='fail', scene=sid, what='contagem de atores difere de A1',
                                 runs=[x['run'] for x in act_bad],
                                 detail=[dict(run=x['run'], total=x['total'], only_ref=x['only_ref'][:10],
                                              only_run=x['only_run'][:10]) for x in act_bad[:5]]))
        if hook_bad:
            findings.append(dict(kind='hooks', severity='fail', scene=sid, what='sequencia de hooks difere de A1',
                                 runs=hook_bad))
        res['transition'] = [[(rep['runs'][r['_key']]['transitions'] + [False] * len(plan_ids))[i] for r in runs]
                             for runs in (RA, RB)]
        fa = [(r['_key'], load_frame(r, sid)) for r in RA]
        fb = [(r['_key'], load_frame(r, sid)) for r in RB]
        missing = [n for n, f in fa + fb if f is None]
        sizes = {len(f) for _, f in fa + fb if f is not None}
        if missing:
            res['frame'] = dict(verdict='ERRO', why='captura ausente', missing=missing)
            findings.append(dict(kind='captura', severity='error', scene=sid, what='captura ausente', runs=missing))
        elif len(sizes) != 1:
            res['frame'] = dict(verdict='ERRO', why='tamanhos de quadro diferentes', sizes=sorted(sizes))
            findings.append(dict(kind='captura', severity='error', scene=sid, what='tamanhos de quadro diferentes'))
        else:
            w = (s0.get('size') or [None])[0]
            st = frame_stats([f for _, f in fa], [f for _, f in fb], w)
            st['verdict'] = frame_verdict(st)
            res['frame'] = st
            if st['verdict'] == 'DIFF':
                d1_only = max(map(int, st['delta_hist'])) == 1
                findings.append(dict(kind='framebuffer', severity='review' if d1_only else 'fail', scene=sid,
                                     d32='so delta 1: REVIEW, QA roda +4 por lado' if d1_only else 'delta >= 2: FAIL',
                                     what=f"{st['diff_stable']} pixels estaveis A!=B (cobertura {st['stable_fraction']:.4%})",
                                     delta_hist=st['delta_hist'], one_channel_d1=st['diff_stable_one_channel_d1'],
                                     bbox=st['bbox']))
        res['covered'] = res['frame'].get('verdict') in ('PASS', 'DIFF')
        rep['scenes'].append(res)

    # ---- cobertura global (D19): >= 6 de 8 cenas com cobertura >= 1%
    covered = [s['id'] for s in rep['scenes'] if s['covered']]
    need = min_covered_scenes(len(plan_ids))
    rep['coverage'] = dict(scenes=len(plan_ids), covered=len(covered), required=need, covered_ids=covered,
                           below_1pct=[s['id'] for s in rep['scenes'] if s['frame'].get('verdict') == 'INCONCLUSIVO'])
    if len(covered) < need:
        findings.append(dict(kind='cobertura', severity='inconclusive',
                             what=f'{len(covered)} de {len(plan_ids)} cenas com cobertura >= 1% (minimo {need})',
                             below_1pct=rep['coverage']['below_1pct']))

    # ---- capturas manuais (ex.: setlocale): diferenca = REVIEW
    rep['manual'] = {}
    for name, pa, pb in manual:
        try:
            wa, ha, xa = read_png(pa)
            wb, hb, xb = read_png(pb)
        except (OSError, ValueError) as e:
            raise UsageError(f'--manual {name}: nao consegui ler o PNG ({e})')
        if (wa, ha) != (wb, hb):
            mres = dict(a=str(pa), b=str(pb), verdict='DIFF', why=f'tamanho {wa}x{ha} x {wb}x{hb}')
        else:
            st = frame_stats([xa], [xb], w=wa)
            mres = dict(a=str(pa), b=str(pb), size=[wa, ha], pixels_diff=st['pixels_diff_raw'],
                        delta_hist=st['delta_hist'], bbox=st['bbox'], verdict='DIFF' if st['pixels_diff_raw'] else 'PASS')
        rep['manual'][name] = mres
        if mres['verdict'] == 'DIFF':
            findings.append(dict(kind='manual', severity='review', name=name,
                                 what=f"captura manual difere ({mres.get('pixels_diff', '?')} px, bbox {mres.get('bbox')})"))

    for s in rep['scenes']:
        sev = {f['severity'] for f in findings if f.get('scene') == s['id']}
        s['verdict'] = 'ERRO' if 'error' in sev else 'FAIL' if 'fail' in sev else 'REVIEW' if 'review' in sev else \
            'INCONCLUSIVO' if s['frame'].get('verdict') == 'INCONCLUSIVO' else 'PASS'
    rep['findings'] = findings
    sev = {f['severity'] for f in findings}
    rep['verdict'] = 'ERRO' if 'error' in sev else 'FAIL' if 'fail' in sev else 'REVIEW' if 'review' in sev else \
        'INCONCLUSIVO' if 'inconclusive' in sev else 'PASS'
    rep['exit_code'] = exit_code(rep['verdict'])
    return rep


def exit_code(verdict):
    """D19: PASS=0, FAIL=1, REVIEW/INCONCLUSIVO=2, erro de uso/captura=3."""
    return {'PASS': EXIT_PASS, 'FAIL': EXIT_FAIL, 'REVIEW': EXIT_REVIEW, 'INCONCLUSIVO': EXIT_REVIEW}.get(verdict, EXIT_ERROR)


def parse_manual(items):
    out = []
    for it in items or []:
        name, _, pair = it.partition('=')
        pa, _, pb = pair.partition(',')
        if not (name and pa and pb):
            raise UsageError(f'--manual invalido: {it} (use NOME=a.png,b.png)')
        out.append((name, Path(pa), Path(pb)))
    return out


def compare(a):
    rep = compare_runs(a.a, a.b, parse_manual(a.manual), tuple(a.save_ignore), control_aa=a.controle_aa)
    Path(a.out).write_text(json.dumps(rep, indent=1, ensure_ascii=False), encoding='utf-8')
    print(json.dumps(dict(verdict=rep['verdict'], exit_code=rep['exit_code'],
                          coverage=f"{rep['coverage']['covered']}/{rep['coverage']['scenes']} (min {rep['coverage']['required']})",
                          scenes={s['id']: [s['verdict'], (s.get('frame') or {}).get('verdict'),
                                            (s.get('frame') or {}).get('stable_fraction'),
                                            (s.get('frame') or {}).get('diff_stable')] for s in rep['scenes']},
                          findings=[f"{f['severity']}:{f['kind']}:{f.get('scene', f.get('run', f.get('side', f.get('file', f.get('name', '')))))}"
                                    for f in rep['findings']]), ensure_ascii=False))
    return rep['exit_code']


# ---------------------------------------------------------------- selftest (sem jogo)
def selftest(_):
    s = Sail(port=0)

    def fake_game():
        c = socket.create_connection(('127.0.0.1', s.port))
        c.sendall(json.dumps({'id': 1, 'type': 'hook', 'hook': {'type': 'OnLoadGame', 'fileNum': 0}}).encode() + b'\0')
        buf = b''
        while b'\0' not in buf:
            buf += c.recv(4096)
        req = json.loads(buf.split(b'\0')[0])
        assert req['type'] == 'command' and req['command'] == 'entrance ee'
        c.sendall(json.dumps({'id': 7, 'type': 'hook', 'hook': {'type': 'OnActorInit', 'actorId': 0, 'params': 3583}}
                             ).encode() + b'\0' +
                  json.dumps({'id': req['id'], 'type': 'result', 'status': 'success'}).encode() + b'\0')
        time.sleep(0.5)
        c.close()
    threading.Thread(target=fake_game, daemon=True).start()
    s.accept(5)
    assert s.wait(hook('OnLoadGame', fileNum=0), 5)
    g = SceneGuard()
    try:
        g.entrance(s, 'ee')
        raise AssertionError('guarda deixou entrance fora de cena')
    except RuntimeError:
        pass
    g.enter('teste')
    m = s.mark()
    g.entrance(s, 'ee')
    assert not g.in_scene
    assert s.wait(hook('OnActorInit'), 5, m)
    s.close()
    tmp = Path(os.environ.get('TEMP', '.')) / f'ab_selftest_{os.getpid()}.png'
    px = bytes([0, 0, 255, 255, 0, 255, 0, 255])
    write_png(tmp, 2, 1, px)
    assert read_png(tmp) == (2, 1, px)
    tmp.unlink()
    plan = json.loads(PLAN_DEFAULT.read_text(encoding='utf-8'))
    assert plan['boot']['file_num'] == 0 and all('entrance' in sc for sc in plan['scenes'])
    print('selftest ok (protocolo Sail, guarda de cena, PNG, plan.json)')
    return 0


def main(argv=None):
    p = ABArgumentParser(description='A/B "sem mods = jogo original" (D12, D16, D19). '
                         'Saida: PASS=0, FAIL=1, REVIEW/INCONCLUSIVO=2, erro de uso/captura=3.')
    sp = p.add_subparsers(dest='cmd', required=True, parser_class=ABArgumentParser)
    r = sp.add_parser('run')
    r.add_argument('--runtime', required=True)
    r.add_argument('--out', required=True)
    r.add_argument('--plan', default=str(PLAN_DEFAULT))
    r.add_argument('--add-mod')
    c = sp.add_parser('compare')
    c.add_argument('--a', nargs='+', required=True, metavar='RUN',
                   help=f'execucoes do lado A (referencia), minimo {MIN_RUNS_PER_SIDE} (D16)')
    c.add_argument('--b', nargs='+', required=True, metavar='RUN',
                   help=f'execucoes do lado B (build Link-Span), minimo {MIN_RUNS_PER_SIDE} (D16)')
    c.add_argument('--manual', action='append', help='NOME=a.png,b.png (captura manual, ex.: setlocale)')
    c.add_argument('--save-ignore', action='append', default=list(SAVE_IGNORE_DEFAULT))
    c.add_argument('--controle-aa', action='store_true',
                   help=f'A/A de controle (D34): minimo {MIN_RUNS_CONTROL_AA} por lado, mesmo exe e oot.o2r nos dois lados')
    c.add_argument('--out', required=True)
    sp.add_parser('selftest')
    a = p.parse_args(argv)
    try:
        return {'run': run, 'compare': compare, 'selftest': selftest}[a.cmd](a)
    except UsageError as e:
        print(f'ERRO: {e}', file=sys.stderr)
        return EXIT_ERROR


if __name__ == '__main__':
    sys.exit(main())

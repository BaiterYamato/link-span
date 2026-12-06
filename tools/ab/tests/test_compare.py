"""Testes do compare do ab_runner 2.2 (SDK-V1-ABTOOL-R4: D38/Q5/D1/D2; R3: R1-R3, Q1-Q3, D32; R2: D16, D19, A1-A7) com execucoes sinteticas (sem jogo).
Uso: python -I -B -m unittest discover -s tests -v   (na pasta ab/)
"""
import argparse, io, json, struct, sys, tempfile, unittest, zlib
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import ab_runner as ab  # noqa: E402

W, H = 4, 2
SCENES = [dict(id='01-a', entrance='bb', scene=52), dict(id='02-b', entrance='ee', scene=85)]
BOOT_LOG = '[t] [z_play_otr.cpp:95] [info] Scene Init - sceneNum: 0x51, entranceIndex: 0xcd'
LS_BOOT = '[t] [ShipLuaBootstrap.cpp:4534] [info] ShipLua inicializando para oot 9.3.0'
UPSTREAM = 'do upstream (sem mod Link-Span)'
N = ab.MIN_RUNS_PER_SIDE
PLAN_V2 = dict(_doc='x', boot=dict(file_num=0, mapselect_key='X'), settle_s=5)
PLAN_V1 = dict(_doc='y', boot_warp=dict(entranceId=187), settle_s=5)


def px(*rgb_list, n=W * H):
    """Quadro BGRA a partir de uma lista de (r, g, b); completa com preto."""
    rgb_list = list(rgb_list) + [(0, 0, 0)] * (n - len(rgb_list))
    return b''.join(bytes((b, g, r, 255)) for r, g, b in rgb_list)


BASE = [(10, 10, 10)] * (W * H)


def frame(changes=None, base=BASE):
    f = list(base)
    for i, v in (changes or {}).items():
        f[i] = v
    return px(*f, n=len(f))


def sav(x=-1840, created=1):
    return {'sections': {'base': {'data': {'horseData': {'pos': {'x': x}}}},
                         'sohStats': {'data': {'fileCreatedAt': created}}}}


def make_run(root, name, frames, mods=(), engine=None, inits=None, save=None, errors=(), actors=None, crash=False,
             legacy=True, exe=None, scenes=None, aborted=None, log=True, linkspan=None, size=(W, H), rt_mods=None,
             plan='v2', o2r=None, rec_extra=None, events=None):
    """Execucao sintetica no formato do run/wrapper do QA. frames: {scene_id: bytes} (scene ausente = sem captura)."""
    scenes = scenes or SCENES
    d = Path(root) / name
    (d / 'shots').mkdir(parents=True)
    (d / 'rt' / 'logs').mkdir(parents=True)
    (d / 'rt' / 'Save').mkdir(parents=True)
    out = []
    for sc in scenes:
        fr = frames.get(sc['id'])
        if fr is not None:
            (d / 'shots' / f"{sc['id']}.bgra").write_bytes(fr)
        out.append(dict(sc, transition_ok=False, size=list(size), frame_sha256='x',
                        actors=(actors or {}).get(sc['id'], [[1, 2], [3, 4]]), hooks=[]))
    rec = dict(exe_sha256=exe or name, mods=list(mods), scenes=out, aborted=aborted)
    if plan == 'v2':
        rec['plan'] = dict(PLAN_V2, scenes=scenes)
    elif plan == 'v1':
        rec['plan'] = dict(PLAN_V1, scenes=scenes)
    elif isinstance(plan, dict):
        rec['plan'] = plan
    if o2r is not None:
        rec['o2r'] = o2r
    rec.update(rec_extra or {})
    if events is not None:
        (d / 'sail-events.jsonl').write_text(''.join(json.dumps(dict(t=tt, msg=dict(type='hook', hook=dict(
            type='OnActorInit', actorId=a, params=q)))) + '\n' for tt, a, q in events), encoding='utf-8')
    if not legacy:
        rec['boot'] = dict(scene_inits=1)
    (d / 'run.json').write_text(json.dumps(rec), encoding='utf-8')
    if rt_mods is not None:
        (d / 'rt' / 'mods').mkdir()
        for n, kind in rt_mods.items():
            if kind == 'file':
                (d / 'rt' / 'mods' / n).write_bytes(b'x')
            else:
                (d / 'rt' / 'mods' / n).mkdir()
                if kind == 'manifest':
                    (d / 'rt' / 'mods' / n / 'manifest.toml').write_text('id = "x"\n', encoding='utf-8')
    lines = [BOOT_LOG]
    if linkspan if linkspan is not None else engine is not None:
        lines.append(LS_BOOT)
    if inits is None:
        inits = [(sc['scene'], int(sc['entrance'], 16)) for sc in scenes]
    lines += [f'[t] [z_play_otr.cpp:95] [info] Scene Init - sceneNum: {s:#x}, entranceIndex: {e:#x}' for s, e in inits]
    if engine:
        lines.append(f'[t] [ShipLuaBootstrap.cpp:1] [info] Link-Span: motor {engine}')
    lines += [f'[t] [x.cpp:1] [error] {e}' for e in errors]
    if crash:
        lines.append('[t] [CrashHandler.cpp:1] [critical] CrashHandler: boom')
    if log:
        (d / 'rt' / 'logs' / 'Ship of Harkinian.log').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    (d / 'rt' / 'Save' / 'file1.sav').write_text(json.dumps(save if save is not None else sav()), encoding='utf-8')
    (d / 'rt' / 'Save' / 'global.sav').write_bytes(b'{"x": 1}')
    return d


def same_frames(f, scenes=None):
    return {sc['id']: f for sc in (scenes or SCENES)}


def side(root, prefix, frames_list, exe=None, engine=None, over=None, **kw):
    """N execucoes de um lado. frames_list: lista de N dicts de quadros (ou 1, repetido). over: {indice: kwargs}."""
    if len(frames_list) == 1:
        frames_list = frames_list * N
    runs = []
    for k, fr in enumerate(frames_list):
        args = dict(kw, exe=exe or f'exe-{prefix}', engine=engine)
        args.update((over or {}).get(k, {}))
        fr = args.pop('frames', fr)
        runs.append(make_run(root, f'{prefix}{k + 1}', fr, **args))
    return runs


def ab_pair(root, a_frames=None, b_frames=None, a_over=None, b_over=None, a_kw=None, b_kw=None):
    """Lado A = upstream (sem linha Link-Span), lado B = build Link-Span com motor do upstream."""
    a = side(root, 'up', a_frames or [same_frames(frame())], over=a_over, **(a_kw or {}))
    b = side(root, 'ls', b_frames or [same_frames(frame())], engine=UPSTREAM, over=b_over, **(b_kw or {}))
    return a, b


def kinds(rep, sev=None):
    return sorted({f['kind'] for f in rep['findings'] if sev is None or f['severity'] == sev})


class Tmp(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.TemporaryDirectory()
        self.root = self.t.name

    def tearDown(self):
        self.t.cleanup()

    def cli(self, *argv):
        o, e = io.StringIO(), io.StringIO()
        with redirect_stdout(o), redirect_stderr(e):
            try:
                code = ab.main([str(x) for x in argv])
            except SystemExit as ex:
                code = ex.code
        return code, o.getvalue() + e.getvalue()


class D16StablePixels(Tmp):
    def test_identical_frames_pass(self):
        a, b = ab_pair(self.root)
        rep = ab.compare_runs(a, b)
        self.assertEqual([s['verdict'] for s in rep['scenes']], ['PASS', 'PASS'])
        self.assertEqual((rep['verdict'], rep['exit_code']), ('PASS', 0))
        self.assertEqual(rep['criteria']['frame_tolerance'], 0)

    def test_diff_only_counts_in_pixels_stable_in_all_runs(self):
        # pixel 0 anima nos dois lados; pixels 5 e 6 estaveis nas 4 execucoes de cada lado e A!=B (delta 1).
        anim = [(200, 0, 0), (0, 200, 0), (0, 0, 200), (9, 9, 9), (77, 0, 0), (0, 77, 0)][:N]
        a, b = ab_pair(self.root,
                       [same_frames(frame({0: c})) for c in anim],
                       [same_frames(frame({0: c[::-1], 5: (11, 10, 10), 6: (10, 11, 10)})) for c in anim])
        rep = ab.compare_runs(a, b)
        f = rep['scenes'][0]['frame']
        self.assertEqual(f['runs'], [N, N])
        self.assertEqual((f['stable'], f['diff_stable'], f['diff_stable_one_channel_d1']), (7, 2, 2))
        self.assertEqual((f['delta_hist'], f['bbox'], f['verdict']), ({'1': 2}, [1, 1, 2, 1], 'DIFF'))
        self.assertEqual((rep['verdict'], rep['exit_code']), ('REVIEW', 2))          # D32: so delta 1

    def test_pixel_unstable_in_only_one_extra_run_is_not_stable(self):
        # D16: pixel 3 igual em A1..A3 e diferente so em A4 -> instavel; a diferenca A!=B nele nao conta.
        a, b = ab_pair(self.root,
                       [same_frames(frame())] * (N - 1) + [same_frames(frame({3: (50, 50, 50)}))],
                       [same_frames(frame({3: (11, 10, 10)}))])
        f = ab.compare_runs(a, b)['scenes'][0]['frame']
        self.assertEqual((f['stable_a'], f['stable'], f['diff_stable'], f['verdict']), (7, 7, 0, 'PASS'))

    def test_count_floor_no_longer_passes(self):
        a, b = ab_pair(self.root,
                       [same_frames(frame({i: (i + 20 * k, 0, 0) for i in range(6)})) for k in range(N)],
                       [same_frames(frame({7: (99, 99, 99)}))])
        f = ab.compare_runs(a, b)['scenes'][0]['frame']
        self.assertEqual((f['diff_stable'], f['verdict']), (1, 'DIFF'))

    def test_more_than_min_runs_accepted(self):
        a = side(self.root, 'up', [same_frames(frame())] * (N + 2))
        b = side(self.root, 'ls', [same_frames(frame())] * (N + 1), engine=UPSTREAM)
        rep = ab.compare_runs(a, b)
        self.assertEqual((rep['scenes'][0]['frame']['runs'], rep['verdict']), ([N + 2, N + 1], 'PASS'))

    def test_fewer_than_min_runs_is_usage_error(self):
        a, b = ab_pair(self.root)
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a[:N - 1], b)
        code, out = self.cli('compare', '--a', *a[:2], '--b', *b, '--out', Path(self.root) / 'c.json')
        self.assertEqual(code, 3, out)

    def test_alpha_is_ignored(self):
        x = frame()
        y = bytes(v if i % 4 != 3 else 0 for i, v in enumerate(x))
        self.assertEqual(ab.frame_stats([x], [y], w=W)['pixels_diff_raw'], 0)


class A2NoTolerance(Tmp):
    def test_delta_one_is_diff_review_d32(self):
        a, b = ab_pair(self.root, b_frames=[same_frames(frame({3: (11, 10, 10)}))])
        rep = ab.compare_runs(a, b)
        self.assertEqual((rep['scenes'][0]['frame']['verdict'], rep['scenes'][0]['verdict']), ('DIFF', 'REVIEW'))
        self.assertEqual((rep['verdict'], rep['exit_code']), ('REVIEW', 2))

    def test_delta_two_is_fail_d32(self):
        a, b = ab_pair(self.root, b_frames=[same_frames(frame({3: (12, 10, 10)}))])
        rep = ab.compare_runs(a, b)
        self.assertEqual((rep['scenes'][0]['verdict'], rep['verdict'], rep['exit_code']), ('FAIL', 'FAIL', 1))

    def test_delta_one_and_two_mixed_is_fail_d32(self):
        a, b = ab_pair(self.root, b_frames=[same_frames(frame({3: (11, 10, 10), 4: (10, 13, 10)}))])
        self.assertEqual(ab.compare_runs(a, b)['exit_code'], 1)

    def test_delta_one_plus_save_is_fail_d32(self):
        a, b = ab_pair(self.root, b_frames=[same_frames(frame({3: (11, 10, 10)}))], b_kw=dict(save=sav(x=1)))
        rep = ab.compare_runs(a, b)
        self.assertEqual((rep['verdict'], rep['exit_code']), ('FAIL', 1))

    def test_frame_tolerance_option_removed(self):
        a, b = ab_pair(self.root)
        code, out = self.cli('compare', '--a', *a, '--b', *b, '--frame-tolerance', '1', '--out', Path(self.root) / 'c.json')
        self.assertEqual(code, 3, out)
        self.assertIn('--frame-tolerance', out)
        code, out = self.cli('compare', '--a', *a, '--b', *b, '--min-stable', '0.5', '--out', Path(self.root) / 'c.json')
        self.assertEqual(code, 3, out)


class A4Coverage(Tmp):
    def test_scene_verdict_threshold_is_one_percent(self):
        st = dict(stable_fraction=0.0099, diff_stable=0)
        self.assertEqual(ab.frame_verdict(st), 'INCONCLUSIVO')
        self.assertEqual(ab.frame_verdict(dict(st, stable_fraction=0.01)), 'PASS')
        self.assertEqual(ab.frame_verdict(dict(stable_fraction=0.01, diff_stable=1)), 'DIFF')
        self.assertEqual(ab.frame_verdict(dict(stable_fraction=0.0099, diff_stable=1)), 'INCONCLUSIVO')

    def test_min_covered_scenes(self):
        self.assertEqual(ab.min_covered_scenes(8), 6)
        self.assertEqual(ab.min_covered_scenes(2), 2)

    def test_coverage_exactly_one_percent_in_100_pixels(self):
        # 100 px: 1 pixel estavel nos dois lados = 1% -> coberta.
        n = 100
        sc = [dict(id='01-a', entrance='bb', scene=52)]
        fa = [{'01-a': px(*([(5, 5, 5)] + [(k, i % 250, 0) for i in range(n - 1)]), n=n)} for k in range(N)]
        fb = [{'01-a': px(*([(5, 5, 5)] + [(0, i % 250, k + 9) for i in range(n - 1)]), n=n)} for k in range(N)]
        a = side(self.root, 'up', fa, scenes=sc, size=(10, 10))
        b = side(self.root, 'ls', fb, engine=UPSTREAM, scenes=sc, size=(10, 10))
        rep = ab.compare_runs(a, b)
        f = rep['scenes'][0]['frame']
        self.assertEqual((f['stable'], f['stable_fraction'], f['verdict']), (1, 0.01, 'PASS'))
        self.assertEqual(rep['verdict'], 'PASS')

    def test_scene_below_one_percent_is_inconclusive_only_on_pixel_axis(self):
        # todos os pixels animam em A na cena 01-a: cobertura 0 -> INCONCLUSIVO; com 2 cenas o minimo e 2 cobertas.
        anim = [same_frames(px(*[(i + 20 * k, 0, 0) for i in range(8)])) for k in range(N)]
        for fr in anim:
            fr['02-b'] = frame()
        a, b = ab_pair(self.root, anim)
        rep = ab.compare_runs(a, b)
        self.assertEqual([s['verdict'] for s in rep['scenes']], ['INCONCLUSIVO', 'PASS'])
        self.assertEqual(rep['coverage']['below_1pct'], ['01-a'])
        self.assertEqual(kinds(rep), ['cobertura'])
        self.assertEqual((rep['verdict'], rep['exit_code']), ('INCONCLUSIVO', 2))

    def test_low_coverage_scene_does_not_hide_hard_failures(self):
        anim = [same_frames(px(*[(i + 20 * k, 0, 0) for i in range(8)])) for k in range(N)]
        a, b = ab_pair(self.root, anim, b_over={2: dict(save=sav(x=5))})
        self.assertEqual(ab.compare_runs(a, b)['verdict'], 'FAIL')

    def test_six_of_eight_rule(self):
        sc8 = [dict(id=f'0{i}-s', entrance=f'{0x10 + i:x}', scene=i) for i in range(1, 9)]

        def run_with(inconclusive):
            root = Path(self.root) / f'r{inconclusive}'
            fa = []
            for k in range(N):
                fr = {}
                for i, s in enumerate(sc8):
                    fr[s['id']] = px(*[(j + 20 * k, 0, 0) for j in range(8)]) if i < inconclusive else frame()
                fa.append(fr)
            a = side(root, 'up', fa, scenes=sc8)
            b = side(root, 'ls', [same_frames(frame(), sc8)], engine=UPSTREAM, scenes=sc8)
            return ab.compare_runs(a, b)
        r2, r3 = run_with(2), run_with(3)
        self.assertEqual((r2['coverage']['covered'], r2['coverage']['required'], r2['verdict']), (6, 6, 'PASS'))
        self.assertEqual((r3['coverage']['covered'], r3['verdict'], r3['exit_code']), (5, 'INCONCLUSIVO', 2))


class A1EveryRunChecked(Tmp):
    def assert_fail_kind(self, kind, a_over=None, b_over=None, **kw):
        a, b = ab_pair(self.root, a_over=a_over, b_over=b_over, **kw)
        rep = ab.compare_runs(a, b)
        self.assertIn(kind, kinds(rep, 'fail'), rep['findings'])
        self.assertEqual((rep['verdict'], rep['exit_code']), ('FAIL', 1))
        return rep

    def test_swap_a2_b2_fails(self):
        a, b = ab_pair(self.root)
        rep = ab.compare_runs([a[0], b[1]] + a[2:], [b[0], a[1]] + b[2:])
        lado = [f for f in rep['findings'] if f['kind'] == 'lado']
        self.assertTrue(any(f.get('side') == 'a' for f in lado) and any(f.get('side') == 'b' for f in lado), lado)
        self.assertEqual((rep['verdict'], rep['exit_code']), ('FAIL', 1))

    def test_swap_with_same_exe_v1_fails_by_mods(self):
        # V1: mesmo exe nos dois lados, B com 1 mod. Trocar a2<->b2 mistura mods num lado.
        a = side(self.root, 'b', [same_frames(frame())], exe='build', engine=UPSTREAM)
        b = side(self.root, 'v', [same_frames(frame())], exe='build', engine='alargado (ha mod Link-Span)',
                 mods=['x.shipmod'], rt_mods={'x.shipmod': 'file'})
        self.assertEqual(ab.compare_runs(a, b)['verdict'], 'PASS')
        rep = ab.compare_runs([a[0], b[1]] + a[2:], [b[0], a[1]] + b[2:])
        self.assertIn('lado', kinds(rep, 'fail'))

    def test_extra_run_aborted(self):
        self.assert_fail_kind('run', b_over={3: dict(aborted='TimeoutError()')})

    def test_extra_run_without_log(self):
        self.assert_fail_kind('log', a_over={2: dict(log=False)})

    def test_extra_run_crash(self):
        self.assert_fail_kind('log', b_over={1: dict(crash=True)})

    def test_extra_run_transition(self):
        rep = self.assert_fail_kind('transicao', b_over={2: dict(inits=[(52, 0xbb)])})
        self.assertEqual(rep['scenes'][1]['transition'][1], [True, True, False] + [True] * (N - 3))

    def test_extra_run_engine_extended_without_mod(self):
        self.assert_fail_kind('motor', b_over={3: dict(engine='alargado (pedido por mod Link-Span)')})

    def test_extra_run_save(self):
        self.assert_fail_kind('save', a_over={1: dict(save=sav(x=-1840.0))})

    def test_extra_run_actors(self):
        self.assert_fail_kind('atores', b_over={2: dict(actors={'01-a': [[1, 2]]})})

    def test_extra_run_error_only_in_b(self):
        self.assert_fail_kind('log', b_over={3: dict(errors=['novo'])})

    def test_extra_run_missing_capture_is_error_not_silent(self):
        a, b = ab_pair(self.root, b_over={3: dict(frames={'02-b': frame()})})
        rep = ab.compare_runs(a, b)
        self.assertEqual(rep['scenes'][0]['frame']['verdict'], 'ERRO')
        self.assertEqual(rep['scenes'][0]['frame']['missing'], ['b4:ls4'])
        self.assertEqual((rep['scenes'][0]['verdict'], rep['verdict'], rep['exit_code']), ('ERRO', 'ERRO', 3))

    def test_frame_size_mismatch_is_error(self):
        a, b = ab_pair(self.root, a_over={1: dict(frames=same_frames(px(n=W * H * 2)))})
        self.assertEqual(ab.compare_runs(a, b)['exit_code'], 3)

    def test_run_without_run_json_is_usage_error(self):
        a, b = ab_pair(self.root)
        (b[2] / 'run.json').unlink()
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a, b)

    def test_duplicate_run_is_usage_error(self):
        a, b = ab_pair(self.root)
        with self.assertRaises(ab.UsageError):
            ab.compare_runs([a[0], a[1], a[2], a[2]], b)


class A3ExitCodes(Tmp):
    def test_mapping(self):
        self.assertEqual([ab.exit_code(v) for v in ('PASS', 'FAIL', 'REVIEW', 'INCONCLUSIVO', 'ERRO')], [0, 1, 2, 2, 3])

    def test_cli_codes(self):
        out = Path(self.root) / 'c.json'
        a, b = ab_pair(self.root)
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', out)[0], 0)
        self.assertEqual(json.loads(out.read_text(encoding='utf-8'))['verdict'], 'PASS')
        root2 = Path(self.root) / 'f'
        a, b = ab_pair(root2, b_frames=[same_frames(frame({3: (12, 10, 10)}))])
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', out)[0], 1)
        root2b = Path(self.root) / 'd1'
        a, b = ab_pair(root2b, b_frames=[same_frames(frame({3: (11, 10, 10)}))])
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', out)[0], 2)
        root3 = Path(self.root) / 'r'
        a, b = ab_pair(root3)
        pa, pb = root3 / 'x.png', root3 / 'y.png'
        ab.write_png(pa, W, H, frame({2: (10, 10, 200)}))
        ab.write_png(pb, W, H, frame())
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--manual', f'm={pa},{pb}', '--out', out)[0], 2)
        self.assertEqual(json.loads(out.read_text(encoding='utf-8'))['verdict'], 'REVIEW')
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--manual', 'semvirgula', '--out', out)[0], 3)
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--manual', f'm={pa},{root3 / "nao.png"}',
                                  '--out', out)[0], 3)

    def test_cli_inconclusive_is_2(self):
        anim = [same_frames(px(*[(i + 20 * k, 0, 0) for i in range(8)])) for k in range(N)]
        a, b = ab_pair(self.root, anim)
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', Path(self.root) / 'c.json')[0], 2)

    def test_parser_error_is_3_not_2(self):
        self.assertEqual(self.cli('compare')[0], 3)
        self.assertEqual(self.cli('naoexiste')[0], 3)


class A5Engine(Tmp):
    def test_linkspan_side_without_engine_line_fails(self):
        a, b = ab_pair(self.root, b_over={k: dict(engine=None, linkspan=True) for k in range(N)})
        rep = ab.compare_runs(a, b)
        self.assertIn('motor', kinds(rep, 'fail'))
        self.assertIn('execucao Link-Span sem linha de motor no log', rep['runs']['b1:ls1']['engine']['why'])

    def test_r1_upstream_on_side_b_passes(self):
        # R1 (D28): o lado B com o 9.3.0 (sem nenhuma linha Link-Span) nao precisa da linha de motor.
        a, b = ab_pair(self.root, b_over={k: dict(engine=None, linkspan=False) for k in range(N)})
        rep = ab.compare_runs(a, b)
        self.assertEqual((kinds(rep), rep['verdict'], rep['exit_code']), ([], 'PASS', 0))
        self.assertFalse(rep['runs']['b1:ls1']['engine']['linkspan'])

    def test_r1_upstream_x_upstream_cli_is_0(self):
        a = side(self.root, 'up', [same_frames(frame())], exe='up')
        b = side(self.root, 'upb', [same_frames(frame())], exe='up')
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', Path(self.root) / 'c.json')[0], 0)

    def test_r1_linkspan_x_linkspan_passes(self):
        a = side(self.root, 'la', [same_frames(frame())], exe='ls', engine=UPSTREAM)
        b = side(self.root, 'lb', [same_frames(frame())], exe='ls', engine=UPSTREAM)
        self.assertEqual(ab.compare_runs(a, b)['verdict'], 'PASS')

    def test_r1_linkspan_without_engine_line_fails_on_either_side(self):
        for over_side in ('a', 'b'):
            root = Path(self.root) / over_side
            over = {k: dict(engine=None, linkspan=True) for k in range(N)}
            a, b = ab_pair(root, a_over=over if over_side == 'a' else None, b_over=over if over_side == 'b' else None)
            rep = ab.compare_runs(a, b)
            self.assertIn('motor', kinds(rep, 'fail'), over_side)
            self.assertEqual(rep['exit_code'], 1)

    def test_side_a_linkspan_without_engine_line_fails(self):
        a, b = ab_pair(self.root, a_over={1: dict(linkspan=True)})
        rep = ab.compare_runs(a, b)
        self.assertIn('motor', kinds(rep, 'fail'))

    def test_upstream_side_a_without_engine_line_is_ok(self):
        rep = ab.compare_runs(*ab_pair(self.root))
        self.assertEqual((rep['runs']['a1:up1']['engine']['linkspan'], rep['verdict']), (False, 'PASS'))

    def test_extended_engine_old_text_without_mod_fails(self):
        a, b = ab_pair(self.root, b_kw=dict(), b_over={k: dict(engine='alargado (ha mod Link-Span)') for k in range(N)})
        self.assertIn('motor', kinds(ab.compare_runs(a, b), 'fail'))

    def test_extended_engine_with_valid_mod_is_not_engine_fail(self):
        over = {k: dict(engine='alargado (ha mod Link-Span)', mods=['x.shipmod'], rt_mods={'x.shipmod': 'file'})
                for k in range(N)}
        rep = ab.compare_runs(*ab_pair(self.root, b_over=over))
        self.assertEqual((rep['runs']['b1:ls1']['engine']['fail'], rep['runs']['b1:ls1']['engine']['mode']),
                         (False, 'alargado'))
        self.assertEqual(rep['verdict'], 'PASS')

    def test_q5_real_upstream_line_containing_alargado_passes_without_mod(self):
        # Q5 (D38): linha real do host (ShipLuaBootstrap.cpp:4565) contem a substring 'alargado' na explicacao.
        real_line = '[19:51:42.832] [ShipLuaBootstrap.cpp:4565] [info] Link-Span: motor do upstream (nenhum mod pediu o alargado)'
        eng = ab.engine_check(dict(mods=[], _log=ab.log_summary([LS_BOOT, real_line])))
        self.assertEqual((eng['mode'], eng['fail'], eng['why']), ('upstream', False, []))
        over = {k: dict(engine='do upstream (nenhum mod pediu o alargado)') for k in range(N)}
        rep = ab.compare_runs(*ab_pair(self.root, b_over=over))
        self.assertEqual((rep['runs']['b1:ls1']['engine']['mode'], rep['runs']['b1:ls1']['engine']['fail']),
                         ('upstream', False))
        self.assertEqual((rep['verdict'], rep['exit_code']), ('PASS', 0))

    def test_q5_real_extended_line_fails_without_mod(self):
        real_line = '[19:51:42.832] [ShipLuaBootstrap.cpp:4563] [info] Link-Span: motor alargado (pedido por mod Link-Span)'
        eng = ab.engine_check(dict(mods=[], _log=ab.log_summary([LS_BOOT, real_line])))
        self.assertEqual((eng['mode'], eng['fail']), ('alargado', True))
        over = {k: dict(engine='alargado (pedido por mod Link-Span)') for k in range(N)}
        rep = ab.compare_runs(*ab_pair(self.root, b_over=over))
        self.assertIn('motor', kinds(rep, 'fail'))
        self.assertEqual((rep['verdict'], rep['exit_code']), ('FAIL', 1))

    def test_q5_engine_check_handles_non_matching_line_defensively(self):
        eng = ab.engine_check(dict(mods=[], _log=dict(engine=['texto qualquer com alargado'], is_linkspan=True)))
        self.assertIsNone(eng['mode'])
        self.assertTrue(eng['fail'])
        self.assertEqual(eng['why'], ['execucao Link-Span sem linha de motor no log'])


class A6ValidMods(Tmp):
    def test_list_valid_mods(self):
        d = Path(self.root) / 'mods'
        d.mkdir()
        (d / 'leia-me.txt').write_bytes(b'x')
        (d / 'a.shipmod').write_bytes(b'x')
        (d / 'B.SHIPMOD').write_bytes(b'x')
        (d / '.shiplua-cache').mkdir()
        (d / 'pasta-mod').mkdir()
        (d / 'pasta-mod' / 'manifest.toml').write_text('id="p"\n', encoding='utf-8')
        (d / 'pasta-sem-manifesto').mkdir()
        self.assertEqual(ab.list_valid_mods(d), ['B.SHIPMOD', 'a.shipmod', 'pasta-mod'])
        self.assertEqual(ab.list_valid_mods(Path(self.root) / 'nao-existe'), [])

    def test_stray_file_does_not_count_as_mod(self):
        # run.json antigo lista 'lixo.txt' como mod; rt\mods so tem lixo.txt -> sem mod -> 'alargado' reprova.
        over = {k: dict(engine='alargado (ha mod Link-Span)', mods=['lixo.txt'], rt_mods={'lixo.txt': 'file'})
                for k in range(N)}
        rep = ab.compare_runs(*ab_pair(self.root, b_over=over))
        self.assertEqual(rep['runs']['b1:ls1']['mods'], [])
        self.assertEqual(rep['runs']['b1:ls1']['mods_listed'], ['lixo.txt'])
        self.assertIn('motor', kinds(rep, 'fail'))

    def test_without_rt_mods_only_shipmod_names_count(self):
        over = {k: dict(mods=['lixo.txt', 'ok.shipmod']) for k in range(N)}
        rep = ab.compare_runs(*ab_pair(self.root, b_over=over))
        self.assertEqual(rep['runs']['b1:ls1']['mods'], ['ok.shipmod'])


class Transitions(Tmp):
    def test_transition_ignores_boot_scene_and_order(self):
        a1 = make_run(self.root, 'a1', same_frames(frame()), inits=[(85, 0xee), (52, 0xbb)], legacy=False)
        self.assertEqual(ab.transitions(ab.load_run(a1)), [True, False])


class Save(Tmp):
    def test_file_created_at_is_ignored(self):
        a, b = ab_pair(self.root, a_over={k: dict(save=sav(created=k)) for k in range(N)},
                       b_over={k: dict(save=sav(created=100 + k)) for k in range(N)})
        rep = ab.compare_runs(a, b)
        f = rep['save']['runs']['b1:ls1']['file1.sav']
        self.assertEqual((f['status'], f['bytes_equal']), ('igual', False))
        self.assertEqual(rep['verdict'], 'PASS')

    def test_int_vs_float_is_type_diff(self):
        a, b = ab_pair(self.root, b_kw=dict(save=sav(x=-1840.0)))
        rep = ab.compare_runs(a, b)
        d = rep['save']['runs']['b1:ls1']['file1.sav']['diffs']
        self.assertEqual(d, [dict(path='sections/base/data/horseData/pos/x', kind='tipo', a=-1840, b=-1840.0)])
        self.assertEqual(len([f for f in rep['findings'] if f['kind'] == 'save']), N)
        self.assertEqual(rep['verdict'], 'FAIL')

    def test_value_and_section_diffs(self):
        a, b = sav(1, 1), sav(2, 1)
        b['sections']['linkspan'] = {'version': 1}
        d = ab.json_diff(a, b, ignore=ab.SAVE_IGNORE_DEFAULT)
        self.assertEqual([(x['path'], x['kind']) for x in d],
                         [('sections/base/data/horseData/pos/x', 'valor'), ('sections/linkspan', 'so_em_b')])

    def test_bool_is_not_number(self):
        self.assertEqual(ab.json_diff({'a': True}, {'a': 1})[0]['kind'], 'valor')


def png_rgba(path, w, h, rows_rgba, filt):
    """PNG RGBA com um filtro fixo por linha (para testar o leitor)."""
    raw = b''
    prev = bytes(w * 4)
    for row in rows_rgba:
        if filt == 0:
            enc = row
        elif filt == 1:
            enc = bytes((row[i] - (row[i - 4] if i >= 4 else 0)) & 255 for i in range(len(row)))
        elif filt == 2:
            enc = bytes((row[i] - prev[i]) & 255 for i in range(len(row)))
        elif filt == 3:
            enc = bytes((row[i] - ((row[i - 4] if i >= 4 else 0) + prev[i]) // 2) & 255 for i in range(len(row)))
        else:
            out = []
            for i in range(len(row)):
                a = row[i - 4] if i >= 4 else 0
                b = prev[i]
                c = prev[i - 4] if i >= 4 else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                out.append((row[i] - (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255)
            enc = bytes(out)
        raw += bytes([filt]) + enc
        prev = row

    def ch(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                           ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))


class R2O2r(Tmp):
    def test_o2r_hashes(self):
        rt = Path(self.root) / 'rt'
        (rt / 'mods').mkdir(parents=True)
        (rt / 'oot.o2r').write_bytes(b'oot')
        (rt / 'soh.o2r').write_bytes(b'soh')
        (rt / 'mods' / 'x.o2r').write_bytes(b'x')
        (rt / 'leia.txt').write_bytes(b'-')
        h = ab.o2r_hashes(rt)
        self.assertEqual(sorted(h), ['mods/x.o2r', 'oot.o2r', 'soh.o2r'])
        self.assertEqual(h['oot.o2r'], ab.sha(rt / 'oot.o2r'))

    def test_oot_o2r_differs_between_sides_is_review(self):
        a, b = ab_pair(self.root, a_kw=dict(o2r={'oot.o2r': 'aaa', 'soh.o2r': 's'}),
                       b_kw=dict(o2r={'oot.o2r': 'bbb', 'soh.o2r': 's'}))
        rep = ab.compare_runs(a, b)
        self.assertEqual(kinds(rep), ['o2r'])
        self.assertEqual((rep['verdict'], rep['exit_code']), ('REVIEW', 2))

    def test_same_oot_o2r_and_other_soh_o2r_passes(self):
        a, b = ab_pair(self.root, a_kw=dict(o2r={'oot.o2r': 'o', 'soh.o2r': 'up'}),
                       b_kw=dict(o2r={'oot.o2r': 'o', 'soh.o2r': 'ls'}))
        self.assertEqual(ab.compare_runs(a, b)['verdict'], 'PASS')

    def test_oot_o2r_differs_inside_side_is_fail(self):
        a, b = ab_pair(self.root, a_kw=dict(o2r={'oot.o2r': 'o'}), b_kw=dict(o2r={'oot.o2r': 'o'}),
                       b_over={2: dict(o2r={'oot.o2r': 'z'})})
        rep = ab.compare_runs(a, b)
        self.assertIn('lado', kinds(rep, 'fail'))
        self.assertEqual(rep['exit_code'], 1)

    def test_old_run_without_field_is_computed_from_rt(self):
        a, b = ab_pair(self.root)
        for d in a + b:
            (d / 'rt' / 'oot.o2r').write_bytes(b'rom')
        (b[3] / 'rt' / 'oot.o2r').write_bytes(b'outra')
        rep = ab.compare_runs(a, b)
        self.assertEqual(rep['runs']['a1:up1']['o2r_source'], 'calculado da copia rt')
        self.assertIn('lado', kinds(rep, 'fail'))

    def test_d2_soh_o2r_differs_inside_side_is_fail(self):
        # D2 (ab_runner.py:959): soh.o2r divergente dentro do mesmo lado gera FAIL 'lado' (codigo 1).
        a, b = ab_pair(self.root,
                       a_kw=dict(o2r={'oot.o2r': 'o', 'soh.o2r': 's-up'}),
                       b_kw=dict(o2r={'oot.o2r': 'o', 'soh.o2r': 's-ls'}),
                       b_over={2: dict(o2r={'oot.o2r': 'o', 'soh.o2r': 's-outro'})})
        rep = ab.compare_runs(a, b)
        self.assertIn('lado', kinds(rep, 'fail'))
        self.assertTrue(any('soh_o2r' in f.get('what', '') and f.get('side') == 'b'
                            for f in rep['findings'] if f['kind'] == 'lado'), rep['findings'])
        self.assertEqual((rep['verdict'], rep['exit_code']), ('FAIL', 1))

    def test_d1_run_records_o2r_in_run_json(self):
        # D1 (ab_runner.py:565): prova que run() grava 'o2r' direto no run.json (sem depender do fallback de load_run).
        src_rt = Path(self.root) / 'src-rt'
        (src_rt / 'mods').mkdir(parents=True)
        (src_rt / 'soh.exe').write_bytes(b'fake-exe')
        (src_rt / 'oot.o2r').write_bytes(b'oot-bytes')
        (src_rt / 'soh.o2r').write_bytes(b'soh-bytes')
        (src_rt / 'mods' / 'extra.o2r').write_bytes(b'mod-o2r-bytes')
        (src_rt / 'shipofharkinian.json').write_text('{}', encoding='utf-8')
        plan_path = Path(self.root) / 'plan.json'
        plan = dict(boot=dict(clear_save_files=[], file_num=0, mapselect_key='X'),
                    connect_timeout_s=0.1, scenes=[])
        plan_path.write_text(json.dumps(plan), encoding='utf-8')
        out = Path(self.root) / 'run-out'

        class FakeSail:
            def __init__(self, events_path=None):
                self.events_path = events_path
            def accept(self, timeout):
                pass
            def close(self):
                pass

        class FakeProc:
            returncode = 0
            def poll(self):
                return 0
            def terminate(self):
                pass
            def wait(self, timeout=None):
                return 0
            def kill(self):
                pass

        args = argparse.Namespace(runtime=str(src_rt), out=str(out), plan=str(plan_path), add_mod=None)
        with mock.patch.object(ab, 'Sail', FakeSail), \
             mock.patch.object(ab.subprocess, 'Popen', return_value=FakeProc()), \
             mock.patch.object(ab, 'boot_to_scene', return_value=1234):
            with redirect_stdout(io.StringIO()):
                rc = ab.run(args)
        self.assertEqual(rc, ab.EXIT_PASS)
        raw = json.loads((out / 'run.json').read_text(encoding='utf-8'))
        expected = {
            'oot.o2r': ab.sha(src_rt / 'oot.o2r'),
            'soh.o2r': ab.sha(src_rt / 'soh.o2r'),
            'mods/extra.o2r': ab.sha(src_rt / 'mods' / 'extra.o2r'),
        }
        self.assertIn('o2r', raw)
        self.assertEqual(raw['o2r'], expected)
        # Remove os .o2r da copia rt para garantir que load_run usa o campo gravado no run.json (nao o fallback :679).
        (out / 'rt' / 'oot.o2r').unlink()
        (out / 'rt' / 'soh.o2r').unlink()
        loaded = ab.load_run(out)
        self.assertEqual(loaded['_o2r_source'], 'run.json')
        self.assertEqual(loaded['_o2r'], expected)


class R3MinRuns(Tmp):
    def test_ab_needs_six(self):
        self.assertEqual(ab.MIN_RUNS_PER_SIDE, 6)
        a, b = ab_pair(self.root)
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a[:5], b)
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b[:5], '--out', Path(self.root) / 'c.json')[0], 3)

    def test_control_aa_six_by_four_is_0(self):
        a = side(self.root, 'up', [same_frames(frame())], exe='up', o2r={'oot.o2r': 'o'})
        b = side(self.root, 'ux', [same_frames(frame())], exe='up', o2r={'oot.o2r': 'o'})[:4]
        out = Path(self.root) / 'c.json'
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', out)[0], 3)      # sem a opcao: D32
        self.assertEqual(self.cli('compare', '--controle-aa', '--a', *a, '--b', *b, '--out', out)[0], 0)
        self.assertEqual(self.cli('compare', '--controle-aa', '--a', *b, '--b', *a, '--out', out)[0], 0)
        rep = json.loads(out.read_text(encoding='utf-8'))
        self.assertEqual((rep['criteria']['control_aa'], rep['criteria']['min_runs_per_side']), (True, 4))
        self.assertEqual(self.cli('compare', '--controle-aa', '--a', *a[:3], '--b', *b, '--out', out)[0], 3)

    def test_control_aa_refuses_other_exe_or_o2r(self):
        a = side(self.root, 'up', [same_frames(frame())], exe='up', o2r={'oot.o2r': 'o'})
        b = side(self.root, 'ls', [same_frames(frame())], exe='ls', o2r={'oot.o2r': 'o'})
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a, b, control_aa=True)
        c = side(self.root, 'uo', [same_frames(frame())], exe='up', o2r={'oot.o2r': 'outra'})
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a, c, control_aa=True)


class Q1Boot(Tmp):
    def test_plan_identity(self):
        b2, p2 = ab.plan_identity(dict(PLAN_V2, scenes=SCENES))
        b1, _ = ab.plan_identity(dict(PLAN_V1, scenes=SCENES))
        self.assertTrue(b2.startswith('v2-fileselect:') and b1.startswith('v1-warppoint:'))
        self.assertEqual(p2, ab.plan_identity(dict(PLAN_V2, scenes=SCENES, _doc='outro texto'))[1])   # _doc nao conta
        self.assertEqual(ab.plan_identity(None), (None, None))
        self.assertIsNone(ab.plan_identity(dict(settle_s=5))[0])

    def test_mixed_boots_is_error_3(self):
        a = side(self.root, 'new', [same_frames(frame())], exe='up')
        b = side(self.root, 'old', [same_frames(frame())], exe='up', plan='v1')
        with self.assertRaises(ab.UsageError) as cm:
            ab.compare_runs(a, b)
        self.assertIn('boots ou planos misturados', str(cm.exception))
        self.assertEqual(self.cli('compare', '--a', *a, '--b', *b, '--out', Path(self.root) / 'c.json')[0], 3)
        mixed = a[:3] + b[:3]
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(mixed, a[3:] + b[3:])

    def test_same_boot_other_plan_is_error_3(self):
        a, b = ab_pair(self.root, b_over={4: dict(plan=dict(PLAN_V2, scenes=SCENES, settle_s=9))})
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a, b)

    def test_run_without_plan_is_error_3(self):
        a, b = ab_pair(self.root, a_over={1: dict(plan=None)})
        with self.assertRaises(ab.UsageError) as cm:
            ab.compare_runs(a, b)
        self.assertIn('sem plano/boot', str(cm.exception))

    def test_recorded_boot_id_wins_over_plan(self):
        a, b = ab_pair(self.root, b_over={0: dict(rec_extra=dict(boot_id='v9-outro', plan_sha256='x'))})
        with self.assertRaises(ab.UsageError):
            ab.compare_runs(a, b)

    def test_old_v1_runs_together_still_compare(self):
        a = side(self.root, 'o', [same_frames(frame())], exe='up', plan='v1')
        b = side(self.root, 'n', [same_frames(frame())], exe='n01', plan='v1', engine=UPSTREAM)
        rep = ab.compare_runs(a, b)
        self.assertEqual(rep['verdict'], 'PASS')
        self.assertEqual(rep['runs']['a1:o1']['boot_source'], 'inferido do plano gravado')


class Q2ActorCount(Tmp):
    def test_extra_copy_of_same_actor_is_reported(self):
        a, b = ab_pair(self.root, b_over={1: dict(actors={'01-a': [[1, 2], [3, 4], [1, 2], [1, 2]]})})
        rep = ab.compare_runs(a, b)
        d = rep['scenes'][0]['actors']['differ']
        self.assertEqual(len(d), 1)
        self.assertEqual(d[0]['run'], 'b2:ls2')
        self.assertEqual((d[0]['total'], d[0]['only_ref'], d[0]['only_run']), ([2, 4], [], [dict(actor=[1, 2], n=2)]))
        self.assertEqual(rep['verdict'], 'FAIL')

    def test_missing_copy_is_reported_on_ref_side(self):
        a, b = ab_pair(self.root, a_kw=dict(actors={'01-a': [[5, 5], [5, 5], [6, 0]], '02-b': [[1, 2]]}),
                       b_kw=dict(actors={'01-a': [[5, 5], [5, 5], [6, 0]], '02-b': [[1, 2]]}),
                       b_over={0: dict(actors={'01-a': [[5, 5], [6, 0]], '02-b': [[1, 2]]})})
        d = ab.compare_runs(a, b)['scenes'][0]['actors']['differ'][0]
        self.assertEqual((d['only_ref'], d['only_run']), ([dict(actor=[5, 5], n=1)], []))


ROCK = [334, 512]
SC1 = [[24, 0], [0, 3583], [1, 2], [3, 4]]
SC2 = [[24, 0], [0, 4095], [7, 7], [8, 8]]


def scene_events(prefix_rocks, gap=0.053):
    """sail-events.jsonl de uma execucao: 2 atores de boot, cena 1 e cena 2; cena 2 com pedras atrasadas da cena 1
    chegando 'gap' s antes do Navi+Player."""
    ev, t = [(0.0, 24, 0), (0.0, 0, 3583)], 10.0
    for a, q in SC1:
        ev.append((t, a, q))
    t = 20.0
    for _ in range(prefix_rocks):
        ev.append((t, *ROCK))
    t += gap
    for i, (a, q) in enumerate(SC2):
        ev.append((t + (0.0001 * i), a, q))
    return ev


class Q3SceneEntry(Tmp):
    def test_split_rule(self):
        acts = [(1.0, *ROCK)] * 8 + [(1.053, 24, 0), (1.0531, 0, 4095), (1.06, 7, 7)]
        self.assertEqual(ab.split_scene_actors(acts), (8, True))
        self.assertEqual(ab.split_scene_actors([(1.0, 24, 0), (1.0, 0, 1)]), (0, True))
        self.assertEqual(ab.split_scene_actors([(1.0, 9, 9), (1.0, 8, 8)]), (0, False))
        # filho do Player fora da janela de 5 ms fica fora
        self.assertEqual(ab.split_scene_actors([(1.0, 24, 0), (1.01, 0, 1)]), (1, True))

    def test_late_actors_of_previous_scene_are_cut_using_jsonl(self):
        # up6-9: 8 pedras da cena anterior entraram na lista da cena 2 so numa execucao B.
        acts = {'01-a': SC1, '02-b': SC2}
        late = {'01-a': SC1, '02-b': [ROCK] * 8 + SC2}
        a, b = ab_pair(self.root, a_kw=dict(actors=acts, events=scene_events(0)),
                       b_kw=dict(actors=acts, events=scene_events(0)),
                       b_over={2: dict(actors=late, events=scene_events(8))})
        rep = ab.compare_runs(a, b)
        self.assertEqual((rep['verdict'], rep['exit_code']), ('PASS', 0), rep['findings'])
        self.assertEqual(rep['runs']['b3:ls3']['actors_source'], 'sail-events.jsonl (corte no Player)')
        self.assertEqual(rep['runs']['b3:ls3']['actors_dropped'], {'02-b': [ROCK] * 8})

    def test_without_jsonl_the_late_actors_count(self):
        acts = {'01-a': SC1, '02-b': SC2}
        late = {'01-a': SC1, '02-b': [ROCK] * 8 + SC2}
        a, b = ab_pair(self.root, a_kw=dict(actors=acts), b_kw=dict(actors=acts), b_over={2: dict(actors=late)})
        rep = ab.compare_runs(a, b)
        self.assertIn('atores', kinds(rep, 'fail'))
        self.assertEqual(rep['runs']['b3:ls3']['actors_source'], 'run.json sem tempos (contado desde o comando)')
        d = rep['scenes'][1]['actors']['differ'][0]
        self.assertEqual(d['only_run'], [dict(actor=ROCK, n=8)])                      # Q2 mostra as 8 pedras

    def test_jsonl_not_aligned_falls_back(self):
        acts = {'01-a': SC1, '02-b': SC2}
        a, b = ab_pair(self.root, a_kw=dict(actors=acts, events=[(0.0, 99, 99)]), b_kw=dict(actors=acts))
        rep = ab.compare_runs(a, b)
        self.assertIn('nao alinha', rep['runs']['a1:up1']['actors_source'])
        self.assertEqual(rep['verdict'], 'PASS')

    def test_run_22_recorded_entry_is_trusted(self):
        sc = [dict(s, actors_entry=dict(rule='player')) for s in SCENES]
        a, b = ab_pair(self.root, a_kw=dict(scenes=sc), b_kw=dict(scenes=sc))
        rep = ab.compare_runs(a, b)
        self.assertEqual(rep['runs']['a1:up1']['actors_source'], 'run.json (corte do run 2.2)')


class Png(unittest.TestCase):
    def test_rgb_roundtrip(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / 'x.png'
            f = frame({1: (1, 2, 3), 7: (250, 128, 0)})
            ab.write_png(p, W, H, f)
            self.assertEqual(ab.read_png(p), (W, H, f))

    def test_rgba_all_filters(self):
        rows = [bytes((x * 37 + y * 11) & 255 for x in range(12)) for y in range(3)]     # 3 px RGBA por linha
        for filt in range(5):
            with tempfile.TemporaryDirectory() as t:
                p = Path(t) / 'x.png'
                png_rgba(p, 3, 3, rows, filt)
                w, h, bgra = ab.read_png(p)
                rgba = b''.join(bytes((bgra[i + 2], bgra[i + 1], bgra[i], bgra[i + 3])) for i in range(0, len(bgra), 4))
                self.assertEqual((w, h, rgba), (3, 3, b''.join(rows)), f'filtro {filt}')

    def test_manual_pair(self):
        with tempfile.TemporaryDirectory() as t:
            a, b = ab_pair(t)
            pa, pb = Path(t) / 'up.png', Path(t) / 'n01.png'
            ab.write_png(pa, W, H, frame({2: (10, 10, 200)}))
            ab.write_png(pb, W, H, frame())
            rep = ab.compare_runs(a, b, manual=[('setlocale', pa, pb)])
            self.assertEqual(rep['manual']['setlocale']['pixels_diff'], 1)
            self.assertEqual(rep['manual']['setlocale']['bbox'], [2, 0, 2, 0])
            self.assertEqual((rep['verdict'], rep['exit_code']), ('REVIEW', 2))


class Guard(unittest.TestCase):
    class FakeSail:
        def __init__(self):
            self.sent = []

        def command(self, text):
            self.sent.append(text)

    def test_entrance_refused_outside_scene(self):
        g, s = ab.SceneGuard(), self.FakeSail()
        with self.assertRaises(RuntimeError):
            g.entrance(s, 'bb')
        self.assertEqual(s.sent, [])

    def test_entrance_needs_confirmation_between_scenes(self):
        g, s = ab.SceneGuard(), self.FakeSail()
        g.enter('map select')
        g.entrance(s, 'bb')
        with self.assertRaises(RuntimeError):      # cena anterior nao confirmada no log
            g.entrance(s, 'ee')
        g.enter('Scene Init 0x34')
        g.entrance(s, 'ee')
        self.assertEqual(s.sent, ['entrance bb', 'entrance ee'])

    def test_wait_scene_init_from_growing_log(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / 'l.log'
            p.write_bytes(BOOT_LOG.encode() + b'\r\n[t] parcial Scene Init - sceneNum: 0x34, entr')
            tail = ab.LogTail(p)
            self.assertIsNone(ab.wait_scene_init(tail, None, 52, 0xbb, 1, 0.2, 0.05))
            with open(p, 'ab') as f:
                f.write(b'anceIndex: 0xbb\r\n')
            self.assertEqual(ab.wait_scene_init(tail, None, 52, 0xbb, 1, 0.5, 0.05), 1)
            self.assertEqual(tail.scene_inits(), [(0x51, 0xcd), (52, 0xbb)])


class Selftest(unittest.TestCase):
    def test_selftest(self):
        self.assertEqual(ab.selftest(None), 0)


if __name__ == '__main__':
    unittest.main()

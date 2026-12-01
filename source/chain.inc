// ---------------------------------------------------------------- chained hook and ball (experimental, CHAIN=n)
// A window option, like inverse and adaptive: instead of one window at a random place, a step cuts the walker's line at
// checkpoints that follow each other along the line (a cursor moves forward step by step): c0 -> c1 -> c2 ... cn,
// each gap a window length drawn as usual. The same k boxes are re-planned over the whole span.
//   segment 1: the beam (hook) runs forward from c0; a ball (backward search) grows from the line's exact board at c1.
//              When beam states touch the ball, the cheapest meeting gives a fix for c0..c1.
//   segment 2: the next beam starts from the board at c1, reached by that cheapest fix, and (CHAINLOOSE=1, default)
//              also from the beam states that touched ball 1, wherever they are; a new ball grows at c2. And so on.
// Every checkpoint reached gives a candidate fix c0..ci (spliced into the rest of the line); the step keeps the one
// that makes the whole line cheapest. Paths and costs are exact, and kept lines are re-rendered and replayed as usual.
static int CH_SEGS = 0, CH_P = 100, CH_LOOSE = 1, CH_SEEDS = 50, CH_X = 0;
static atomic<i64> CH_STEPS{0}, CH_FIXES{0}, CH_KEPT{0}, CH_DEPTH[9];
struct ChainFix { int e; u64 c; vector<int> box, dir; };
struct ChainHB {
    typedef HookBall::Node Node; typedef HookBall::Flat Flat;
    Walker W; Freeze FZ;
    vector<vector<u64>> SL; vector<int> qpos, skBox, skDir, skOf;
    vector<Node> S[2]; Flat seen[2], byLay[2];
    void init() { W.init(); FZ.init(); }
    static FKey layKey(int j, int k, const int* r) { return fkMake(j, 0, k, r); }
    void path(u32 f, u32 b, vector<int>& oBox, vector<int>& oDir) {
        oBox.clear(); oDir.clear();
        for (u32 x = f; S[0][x].parent != UINT32_MAX; x = S[0][x].parent) { oBox.push_back(S[0][x].box); oDir.push_back(S[0][x].dir); }
        reverse(oBox.begin(), oBox.end()); reverse(oDir.begin(), oDir.end());
        for (u32 x = b; S[1][x].parent != UINT32_MAX; x = S[1][x].parent) { oBox.push_back(S[1][x].box); oDir.push_back(S[1][x].dir); } }
    int reg(int s, int k, u32 id) {   // index node id in the tables if it is new or cheaper; returns id or -1
        Node& nd = S[s][id]; FKey K = fkMake(nd.j, nd.p, k, nd.r); bool isNew; int e = seen[s].insert(K, id, isNew);
        if (!isNew) { u32 oid = seen[s].vals[e]; if (!(nd.g < S[s][oid].g)) return -1; seen[s].vals[e] = id; }
        int le = byLay[s].insert(layKey(nd.j, k, nd.r), UINT32_MAX, isNew); nd.nextLay = byLay[s].vals[le]; byLay[s].vals[le] = id; return id; }
    int add(int s, int k, Node& nd) { S[s].push_back(nd); int r = reg(s, k, S[s].size() - 1); if (r < 0) S[s].pop_back(); return r; }
    // c0, p0: board and player before the span; wBox/wDir: the span's pushes; cps: checkpoint pushes (indexes into
    // wBox, increasing, the last = wBox.size() - 1; none of them belongs to a re-planned box); rs: start squares of the
    // k boxes; rgAt[e]: their squares right after checkpoint push e; bounds[e]: a fix c0..cps[e] must cost less.
    bool run(const u64* c0, int p0, const vector<int>& wBox, const vector<int>& wDir, const vector<char>& inR, const vector<int>& cps,
             const int* rs, const vector<array<int, 16>>& rgAt, int k, const vector<u64>& bounds, i64 budget, int forbidSq,
             vector<ChainFix>& fixes, i64& nodes) {
        fixes.clear(); nodes = 0;
        int n = wBox.size(), E = cps.size(); skBox.clear(); skDir.clear(); skOf.assign(n, -1);
        for (int i = 0; i < n; i++) if (!inR[i]) { skOf[i] = skBox.size(); skBox.push_back(wBox[i]); skDir.push_back(wDir[i]); }
        int m = skBox.size(); if (m == 0 || E == 0) return false;
        vector<int> J(E); for (int e = 0; e < E; e++) { if (skOf[cps[e]] < 0) return false; J[e] = skOf[cps[e]] + 1; }
        SL.resize(m + 1); qpos.assign(m, 0);
        vector<u64> c(c0, c0 + NW); for (int a = 0; a < k; a++) cb(c.data(), rs[a]);
        for (int j = 0; j < m; j++) { SL[j] = c; cb(c.data(), skBox[j]); sb(c.data(), nb[skBox[j]][skDir[j]]); qpos[j] = nb[skBox[j]][OPP[skDir[j]]]; } SL[m] = c;
        vector<u64> sufMax(E + 1, 0); for (int e = E - 1; e >= 0; e--) sufMax[e] = max(sufMax[e + 1], bounds[e]);
        for (int s = 0; s < 2; s++) { S[s].clear(); seen[s].reset(10); byLay[s].reset(10); }
        Node st0; st0.j = 0; st0.p = p0; memcpy(st0.r, rs, sizeof(int) * k); st0.parent = UINT32_MAX; st0.box = st0.dir = -1; st0.g = 0; st0.h = 0;
        add(0, k, st0);
        vector<u32> layer[2]; layer[0] = {0};
        vector<u64> lay(NW); struct Ch { int h; Node nd; }; vector<Ch> ch;
        int tg[16], src[16];
        for (int e = 0; e < E; e++) {
            int jE = J[e], jS = e ? J[e - 1] : 0;
            for (int a = 0; a < k; a++) tg[a] = rgAt[e][a]; sort(tg, tg + k);
            if (e) { for (int a = 0; a < k; a++) src[a] = rgAt[e - 1][a]; } else { for (int a = 0; a < k; a++) src[a] = rs[a]; } sort(src, src + k);
            auto hF = [&](int j, const int* r) { if (j > jE) return -1; int h = 0; for (int a = 0; a < k; a++) { int best = 65535; for (int b = 0; b < k; b++) best = min<int>(best, PD[(size_t)r[a] * N + tg[b]]); if (best == 65535) return -1; h += best; } return h + (jE - j); };
            auto hB = [&](int j, const int* r) { int h = 0; for (int a = 0; a < k; a++) { int best = 65535; for (int b = 0; b < k; b++) best = min<int>(best, PD[(size_t)src[b] * N + r[a]]); if (best == 65535) return -1; h += best; } return h + max(0, j - jS); };
            // ball e: a fresh backward search from the line's board right after checkpoint push e
            S[1].clear(); seen[1].reset(10); byLay[1].reset(10);
            Node gl; gl.j = jE; gl.p = skBox[jE - 1]; memcpy(gl.r, tg, sizeof(int) * k); gl.parent = UINT32_MAX; gl.box = gl.dir = -1; gl.g = 0; gl.h = hB(jE, tg);
            add(1, k, gl); layer[1] = {0};
            { vector<u32> keep; for (u32 id : layer[0]) { int h = hF(S[0][id].j, S[0][id].r); if (h < 0) continue; S[0][id].h = (int)(S[0][id].g >> SH) + HB_WH * h; keep.push_back(id); } layer[0].swap(keep); }
            if (layer[0].empty()) break;
            u64 best = UINT64_MAX; u32 bf = 0, bb = 0; int meetDepth = -1, depth = 0; vector<u32> met; unordered_set<u32> metSet;
            auto tryMeet = [&](int s, u32 id) {
                const Node& x = S[s][id]; int le = byLay[1 - s].find(layKey(x.j, k, x.r)); if (le < 0) return;
                for (u32 o = byLay[1 - s].vals[le]; o != UINT32_MAX; o = S[1 - s][o].nextLay) { const Node& y = S[1 - s][o]; if (!W.reach(y.p)) continue;
                    u32 fId = s == 0 ? id : o; if (metSet.insert(fId).second) met.push_back(fId);
                    u64 tot = x.g + y.g + cost(W.dist[y.p], 0); if (!(tot < best && tot < bounds[e])) continue;
                    best = tot; bf = fId; bb = s == 0 ? o : id; if (meetDepth < 0) meetDepth = depth; } };
            bool out = false;
            while (meetDepth < 0 || depth < meetDepth + CH_X) {
                bool any = false;
                for (int s = 0; s < 2; s++) {
                    vector<u32>& Ly = layer[s]; if (Ly.empty()) continue;
                    sort(Ly.begin(), Ly.end(), [&](u32 a, u32 b) { const Node& A = S[s][a]; const Node& B = S[s][b]; return A.h != B.h ? A.h < B.h : A.g < B.g; });
                    vector<u32> next;
                    for (u32 id : Ly) {
                        if (++nodes > budget) { out = true; break; }
                        Node x = S[s][id];
                        for (int w = 0; w < NW; w++) lay[w] = SL[x.j][w]; for (int a = 0; a < k; a++) sb(lay.data(), x.r[a]);
                        W.bfs(lay.data(), x.p);
                        tryMeet(s, id);
                        ch.clear();
                        auto offer = [&](Node& y, int h) { if (h < 0) return; y.h = (int)(y.g >> SH) + HB_WH * h; ch.push_back({y.h, y}); };
                        if (s == 0) {
                            if (x.j >= jE) continue;   // past this segment's skeleton: only a meeting can use it
                            { int q = qpos[x.j], t = nb[skBox[x.j]][skDir[x.j]];
                              if (W.reach(q) && !tb(lay.data(), t)) { Node y = x; y.j = x.j + 1; y.p = skBox[x.j]; y.parent = id; y.box = skBox[x.j]; y.dir = skDir[x.j]; y.g = x.g + cost(W.dist[q] + 1, 1); offer(y, hF(y.j, y.r)); } }
                            for (int a = 0; a < k; a++) for (int d = 0; d < 4; d++) { int b = x.r[a], q = nb[b][OPP[d]], t = nb[b][d];
                                if (q < 0 || t < 0 || t == forbidSq || !W.reach(q) || tb(lay.data(), t) || deadSq[t]) continue;
                                cb(lay.data(), b); sb(lay.data(), t); bool dl = !isGoal[t] && FZ.deadlock(lay.data(), t); cb(lay.data(), t); sb(lay.data(), b); if (dl) continue;
                                Node y = x; y.r[a] = t; y.p = b; y.parent = id; y.box = b; y.dir = d; y.g = x.g + cost(W.dist[q] + 1, 1); offer(y, hF(y.j, y.r)); }
                        } else {
                            if (x.j >= 1) { int sq = skBox[x.j - 1], qp = qpos[x.j - 1];
                                if (W.reach(sq)) { bool clash = false; for (int a = 0; a < k; a++) if (x.r[a] == qp || x.r[a] == sq) clash = true;
                                    if (!clash) { Node y = x; y.j = x.j - 1; y.p = qp; y.parent = id; y.box = sq; y.dir = skDir[x.j - 1]; y.g = x.g + cost(W.dist[sq] + 1, 1); offer(y, hB(y.j, y.r)); } } }
                            if (x.j < jE) for (int a = 0; a < k; a++) for (int d = 0; d < 4; d++) { int t = x.r[a], b = nb[t][OPP[d]]; if (b < 0) continue; int pl = nb[b][OPP[d]];
                                if (pl < 0 || t == forbidSq || deadSq[b] || !W.reach(b) || tb(lay.data(), pl)) continue;
                                cb(lay.data(), t); sb(lay.data(), b); bool dl = !isGoal[b] && FZ.deadlock(lay.data(), b); cb(lay.data(), b); sb(lay.data(), t); if (dl) continue;
                                Node y = x; y.r[a] = b; y.p = pl; y.parent = id; y.box = b; y.dir = d; y.g = x.g + cost(W.dist[b] + 1, 1); offer(y, hB(y.j, y.r)); }
                        }
                        if ((int)ch.size() > HB_BRANCH) { nth_element(ch.begin(), ch.begin() + HB_BRANCH, ch.end(), [](const Ch& a, const Ch& b) { return a.h < b.h; }); ch.resize(HB_BRANCH); }
                        for (auto& c2 : ch) { if (s == 0 ? c2.nd.g >= sufMax[e] : c2.nd.g >= bounds[e]) continue; int nid = add(s, k, c2.nd); if (nid >= 0) next.push_back(nid); }
                        if ((int)next.size() > HB_LAYER) break;
                    }
                    if (out) break;
                    Ly.swap(next); any = any || !Ly.empty();
                }
                if (out) break;
                depth++;
                if (!any) break;
            }
            if (best == UINT64_MAX) break;   // no beam state reached this ball: the chain ends here
            ChainFix fx; fx.e = e; fx.c = best; path(bf, bb, fx.box, fx.dir); fixes.push_back(fx); CH_DEPTH[min(e, 8)]++;
            if (e + 1 == E || out) break;
            // the board at checkpoint e, reached by the cheapest fix, becomes a forward node (its ball path replayed forwards)
            u32 prev = bf;
            for (u32 x = bb; S[1][x].parent != UINT32_MAX; x = S[1][x].parent) { const Node& from = S[1][S[1][x].parent];
                Node y = from; y.parent = prev; y.box = S[1][x].box; y.dir = S[1][x].dir; y.g = best - from.g; S[0].push_back(y); prev = S[0].size() - 1; reg(0, k, prev); }
            vector<u32> seeds{prev};
            if (CH_LOOSE) {   // and the beam states that touched the ball, cheapest first
                sort(met.begin(), met.end(), [&](u32 a, u32 b) { return S[0][a].g < S[0][b].g; });
                for (u32 id : met) { if ((int)seeds.size() >= CH_SEEDS) break; if (id != prev) seeds.push_back(id); } }
            layer[0] = seeds;
        }
        return !fixes.empty();
    }
};
static vector<ChainHB> chs;

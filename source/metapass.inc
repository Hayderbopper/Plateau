// metapass.inc - meta-position windows (experimental, META=1/2/3)
//
// A meta position is a set of boards that can all reach each other. On a solution line, a push that can't be
// undone (straight back, or by a short search of undoable pushes) ends one meta position and starts the next: an
// exit. Any route from a board to a later board of the same line can only pass through the meta positions between
// them, so the search between two exits needs no membership tests at all.
//
// A meta step takes two exit boundaries i < j of the line, the exact board after exit i and the exact board before
// push j, and runs an A* on moves (all boxes free, any pushes) from the first board to the second, with the player
// ending where push j needs him. If the route is cheaper, it is spliced in. Because the end board is fixed but the
// route inside is free, the step can change which pushes happen inside the meta positions and in what order, and
// (with j spanning several exits) which exits are used.
static int MP_ON = 0; static double MP_T = 1.0, MP_MAX = 2.0; static i64 MP_NODES = 200000; static int MP_WMAX = 80;
static atomic<i64> MP_RUNS{0}, MP_WINS{0}, MP_FAIL{0}, MP_STUCKN{0}; static i64 MP_STUCK = 1500, MP_EVERY = 300; static double MP_WH = 1.0, MP_WT = 1e9; static int MP_SIDE = 0, MP_SPAN = 4; static i64 MP_CB = 0; static atomic<i64> MP_CBN{0}, MP_CBBACK{0};

struct BoardKeyHash { size_t operator()(const vector<u64>& k) const { u64 h = 1469598103934665603ULL; for (u64 x : k) { h ^= x; h *= 1099511628211ULL; h ^= h >> 29; } return h; } };
struct MetaPass {
    struct Node { u64 g; i64 gm, gp; int par, box, dir, p; };
    vector<Node> nodes; vector<u64> arena; vector<int> dist, q; vector<int> mark; int stamp = 0;
    void init() { dist.assign(N, 0); q.resize(N); mark.assign(N, 0); }
    // BFS from p in layout c; dist valid where mark==stamp
    void bfs(const u64* c, int p) { stamp++; int h = 0, t = 0; q[t++] = p; mark[p] = stamp; dist[p] = 0;
        while (h < t) { int x = q[h++]; for (int d = 0; d < 4; d++) { int y = nb[x][d]; if (y < 0 || mark[y] == stamp || tb(c, y)) continue; mark[y] = stamp; dist[y] = dist[x] + 1; q[t++] = y; } } }
    bool reached(int s) const { return mark[s] == stamp; }
    // board before push k of P (k = n means the end), player square
    static void boardAt(const Pushes& P, int k, vector<u64>& c, int& p) { c = BOX0; p = PLAYER0;
        for (int i = 0; i < k; i++) { int b = P.box[i], d = P.dir[i]; cb(c.data(), b); sb(c.data(), nb[b][d]); p = b; } }
    // straight-back test of push k (board before it in c, player p): the box's new square was reachable before,
    // and after the push the player can reach the far side
    bool straightBack(vector<u64>& c, int p, int b, int d) { int t = nb[b][d];
        bfs(c.data(), p); if (!reached(t)) return false; cb(c.data(), b); sb(c.data(), t);
        int far = nb[t][d]; bool ok = false; if (far >= 0 && !tb(c.data(), far)) { bfs(c.data(), b); ok = reached(far); }
        cb(c.data(), t); sb(c.data(), b); return ok; }
    // exits along P: indices k such that push k can't be undone. Straight back is tested first; with METACB > 0 a push
    // that fails it also gets a search (any pushes, boxes interchangeable, up to METACB boards) from the board after it
    // back to the board before it. Found = same meta position = not a cut. Results are cached per thread.
    unordered_map<u64, char> cbMemo;
    static u64 hashBoard(const u64* c, int p) { u64 h = 1469598103934665603ULL ^ (u64)p; for (int w = 0; w < NW; w++) { h ^= c[w]; h *= 1099511628211ULL; h ^= h >> 31; } return h; }
    int regionMin(const u64* c, int p) { bfs(c, p); int mn = p; for (int i = 0; i < N; i++) if (mark[i] == stamp && i < mn) mn = i; return mn; }
    bool canGetBack(const vector<u64>& cA, int pA, const vector<u64>& cT, int pT) {
        int tMin = regionMin(cT.data(), pT);
        u64 key = hashBoard(cA.data(), regionMin(cA.data(), pA)) * 31 + hashBoard(cT.data(), tMin);
        auto it = cbMemo.find(key); if (it != cbMemo.end()) return it->second; MP_CBN++;
        static thread_local Freeze FZ; if ((int)FZ.mark.size() != N) FZ.init();
        unordered_set<vector<u64>, BoardKeyHash> seen; vector<vector<u64>> boards; vector<int> pls;
        priority_queue<pair<int, int>, vector<pair<int, int>>, greater<pair<int, int>>> open;
        auto add = [&](const u64* c, int p) { vector<u64> k(c, c + NW); k.push_back((u64)regionMin(c, p)); if (!seen.insert(k).second) return false;
            int h = hpush(c, cT.data()); if (h >= (1 << 20)) return false; boards.emplace_back(c, c + NW); pls.push_back(p); open.push({h, (int)boards.size() - 1}); return true; };
        add(cA.data(), pA); bool found = false; i64 n = 0; vector<u64> c(NW);
        while (!open.empty() && n < MP_CB && !found) { int id = open.top().second; open.pop(); n++;
            c = boards[id]; int p = pls[id]; bfs(c.data(), p);
            vector<pair<int,int>> mv; for (int w = 0; w < NW; w++) { u64 m = c[w]; while (m) { int b = w * 64 + __builtin_ctzll(m); m &= m - 1;
                for (int d = 0; d < 4; d++) { int pq = nb[b][OPP[d]], t = nb[b][d]; if (pq < 0 || t < 0 || !reached(pq) || tb(c.data(), t) || deadSq[t]) continue; mv.push_back({b, d}); } } }
            for (auto [b, d] : mv) { int t = nb[b][d]; cb(c.data(), b); sb(c.data(), t);
                if (c == cT && regionMin(c.data(), b) == tMin) { found = true; break; }
                // a box frozen for good on a square the target board leaves empty: that board can never get back
                bool dead = FZ.deadlock(c.data(), t); if (dead) { dead = false; for (int x : FZ.frozen) if (!tb(cT.data(), x)) dead = true; }
                if (!dead) add(c.data(), b);
                cb(c.data(), t); sb(c.data(), b); } }
        if (found) MP_CBBACK++;
        if (cbMemo.size() > 200000) cbMemo.clear(); cbMemo[key] = found; return found; }
    vector<int> exits(const Pushes& P) { vector<int> ex; vector<u64> c = BOX0; int p = PLAYER0; int n = P.box.size();
        for (int k = 0; k < n; k++) { int b = P.box[k], d = P.dir[k];
            bool cut = !straightBack(c, p, b, d);
            if (cut && MP_CB > 0) { vector<u64> a = c; cb(a.data(), b); sb(a.data(), nb[b][d]); if (canGetBack(a, b, c, p)) cut = false; }
            if (cut) ex.push_back(k);
            cb(c.data(), b); sb(c.data(), nb[b][d]); p = b; }
        return ex; }
    // lower bound on pushes from layout c to layout T: each box off T needs at least its push distance to a free T square
    int hpush(const u64* c, const u64* T) { int s = 0;
        for (int w = 0; w < NW; w++) { u64 m = c[w] & ~T[w]; while (m) { int b = w * 64 + __builtin_ctzll(m); m &= m - 1; int best = 65535;
            for (int w2 = 0; w2 < NW; w2++) { u64 m2 = T[w2] & ~c[w2]; while (m2) { int t = w2 * 64 + __builtin_ctzll(m2); m2 &= m2 - 1; int v = PD[(size_t)b * N + t]; if (v < best) best = v; } }
            if (best == 65535) return 1 << 20; s += best; } }
        int s2 = 0;   // the other side: every free target square needs some box pushed onto it
        for (int w = 0; w < NW; w++) { u64 m = T[w] & ~c[w]; while (m) { int t = w * 64 + __builtin_ctzll(m); m &= m - 1; int best = 65535;
            for (int w2 = 0; w2 < NW; w2++) { u64 m2 = c[w2] & ~T[w2]; while (m2) { int b = w2 * 64 + __builtin_ctzll(m2); m2 &= m2 - 1; int v = PD[(size_t)b * N + t]; if (v < best) best = v; } }
            if (best == 65535) return 1 << 20; s2 += best; } }
        return max(s, s2); }
    // A* on (layout, exact player square) from the board before push i to the board before push j of P; the player must
    // then be able to walk to qEnd (the square push j needs; -1 at the end of the line). Fills route and returns true if
    // a route cheaper than `bound` (in cost() units) is found.
    bool run(const Pushes& P, int i, int j, i64 budget, Pushes& route, i64& outM, i64& outP, u64 bound) {
        vector<u64> c0, cT; int p0, pT; boardAt(P, i, c0, p0); boardAt(P, j, cT, pT);
        int qEnd = j < (int)P.box.size() ? nb[P.box[j]][OPP[P.dir[j]]] : -1;
        nodes.clear(); arena.clear();
        unordered_map<vector<u64>, u64, BoardKeyHash> best; best.reserve(budget * 2);
        priority_queue<pair<u64, int>, vector<pair<u64, int>>, greater<pair<u64, int>>> open;
        auto keyOf = [&](const u64* c, int p) { vector<u64> k(c, c + NW); k.push_back((u64)p); return k; };
        auto push = [&](const u64* c, int p, i64 gm, i64 gp, int par, int box, int dir) {
            int h = hpush(c, cT.data()); if (h >= (1 << 20)) return;
            u64 f = cost(gm + h, gp + h); if (f >= bound) return;
            if (MP_WH != 1.0) { i64 hw = (i64)llround(h * MP_WH); f = cost(gm + hw, gp + hw); }
            auto k = keyOf(c, p); auto it = best.find(k); u64 g = cost(gm, gp); if (it != best.end() && it->second <= g) return; best[k] = g;
            int id = nodes.size(); nodes.push_back({g, gm, gp, par, box, dir, p}); arena.insert(arena.end(), c, c + NW); open.push({f, id}); };
        push(c0.data(), p0, 0, 0, -1, -1, -1);
        static thread_local Freeze FZ; if ((int)FZ.mark.size() != N) FZ.init();
        vector<u64> c(NW); i64 expanded = 0;
        double tStart = nowSec();
        while (!open.empty() && expanded < budget) {
            if ((expanded & 255) == 0 && (nowSec() - tStart) * 1000 > MP_WT) break;
            auto [f, id] = open.top(); open.pop(); Node nd = nodes[id];
            memcpy(c.data(), &arena[(size_t)id * NW], NW * 8);
            { auto it = best.find(keyOf(c.data(), nd.p)); if (it != best.end() && it->second < nd.g) continue; }
            expanded++;
            bfs(c.data(), nd.p);
            if (c == cT && (qEnd < 0 || reached(qEnd))) { // goal: add the walk to qEnd
                i64 gm = nd.gm + (qEnd < 0 ? 0 : dist[qEnd]); u64 tc = cost(gm, nd.gp);
                if (tc < bound) { route.box.clear(); route.dir.clear(); for (int x = id; nodes[x].par >= 0; x = nodes[x].par) { route.box.push_back(nodes[x].box); route.dir.push_back(nodes[x].dir); }
                    reverse(route.box.begin(), route.box.end()); reverse(route.dir.begin(), route.dir.end()); outM = gm; outP = nd.gp; return true; }
                continue; }
            for (int w = 0; w < NW; w++) { u64 m = c[w]; while (m) { int b = w * 64 + __builtin_ctzll(m); m &= m - 1;
                for (int d = 0; d < 4; d++) { int pq = nb[b][OPP[d]], t = nb[b][d]; if (pq < 0 || t < 0 || !reached(pq) || tb(c.data(), t) || deadSq[t]) continue;
                    i64 gm = nd.gm + dist[pq] + 1, gp = nd.gp + 1;
                    cb(c.data(), b); sb(c.data(), t);
                    bool dead = FZ.deadlock(c.data(), t) && !tb(cT.data(), t);   // a frozen box off a goal; the target board itself is never one
                    if (!dead) push(c.data(), b, gm, gp, id, b, d);
                    cb(c.data(), t); sb(c.data(), b); } } }
        }
        return false;
    }
};
static vector<MetaPass> MPS;
// stats by span (meta positions crossed, 1..4) and window length band (pushes /10)
static atomic<i64> MS_TRY[17][9], MS_WIN[17][9], MS_GAIN[17][9]; static atomic<i64> MS_US[17][9];
static void metaStats() { LOG("meta window stats (span x length band): tries / wins / gain / ms per try\n");
    for (int s = 1; s <= 16; s++) for (int b = 0; b < 9; b++) if (MS_TRY[s][b]) LOG("  span %d, %d-%d pushes: %lld tries, %lld wins, gain %lld, %.1f ms\n", s, b * 10, b * 10 + 9, (long long)MS_TRY[s][b].load(), (long long)MS_WIN[s][b].load(), (long long)MS_GAIN[s][b].load(), MS_US[s][b].load() / 1000.0 / MS_TRY[s][b].load()); }

// one meta step on line L (walker tid). Returns true and updates L if a cheaper line was found.
static bool metaStep(Line& L, mt19937& rng, int tid) {
    MetaPass& M = MPS[tid]; int n = L.P.box.size(); if (n < 2) return false;
    vector<int> ex = M.exits(L.P); vector<int> cut; cut.push_back(0); for (int k : ex) if (k > 0) cut.push_back(k + 1 <= n ? k + 1 : n); cut.push_back(n);
    // cut points are boards right after an exit push (start of a meta position); also the start and the end
    sort(cut.begin(), cut.end()); cut.erase(unique(cut.begin(), cut.end()), cut.end());
    if (cut.size() < 2) return false;
    double t0 = nowSec(); bool imp = false;
    for (int tries = 0; tries < 50 && nowSec() - t0 < MP_MAX; tries++) {
        int a = rng() % (cut.size() - 1), span = 1 + rng() % MP_SPAN; int b = min<int>(cut.size() - 1, a + span);
        int i = cut[a], j = cut[b]; if (j - i < 2) continue; if (j - i > MP_WMAX) { j = i + MP_WMAX; auto it = upper_bound(cut.begin(), cut.end(), j); if (it == cut.begin()) continue; j = *prev(it); if (j - i < 2) continue; }
        // cost of the line's own stretch i..j (walks + pushes, plus the walk to push j)
        Pushes head; head.box.assign(L.P.box.begin(), L.P.box.begin() + i); head.dir.assign(L.P.dir.begin(), L.P.dir.begin() + i);
        Pushes route; i64 rm, rp; MP_RUNS++;
        // bound: whole new line must be cheaper; compute own stretch cost by rendering prefix sums
        static thread_local Walker W; if ((int)W.dist.size() != N) W.init();
        i64 sm = 0, sp = 0; { vector<u64> c; int p; MetaPass::boardAt(L.P, i, c, p);
            for (int k = i; k < j; k++) { int bx = L.P.box[k], d = L.P.dir[k]; W.bfs(c.data(), p); sm += W.dist[nb[bx][OPP[d]]] + 1; sp++; cb(c.data(), bx); sb(c.data(), nb[bx][d]); p = bx; }
            if (j < n) { W.bfs(c.data(), p); sm += W.dist[nb[L.P.box[j]][OPP[L.P.dir[j]]]]; } }
        int spanK = b - a, band = min(8, (j - i) / 10); double tw = nowSec(); MS_TRY[spanK][band]++;
        bool okR = M.run(L.P, i, j, MP_NODES, route, rm, rp, cost(sm, sp) + (MP_SIDE ? 1 : 0));
        if (okR && MP_SIDE && route.box.size() == (size_t)(j - i) && equal(route.box.begin(), route.box.end(), L.P.box.begin() + i) && equal(route.dir.begin(), route.dir.end(), L.P.dir.begin() + i)) okR = false;   // the same route
        MS_US[spanK][band] += (i64)((nowSec() - tw) * 1e6);
        if (!okR) { MP_FAIL++; continue; }
        MS_WIN[spanK][band]++; MS_GAIN[spanK][band] += (METRIC == 0 ? sm - rm : sp - rp);
        Pushes np = head; np.box.insert(np.box.end(), route.box.begin(), route.box.end()); np.dir.insert(np.dir.end(), route.dir.begin(), route.dir.end());
        np.box.insert(np.box.end(), L.P.box.begin() + j, L.P.box.end()); np.dir.insert(np.dir.end(), L.P.dir.begin() + j, L.P.dir.end());
        Line nl; if (render(np, nl) && (lineCost(nl) < lineCost(L) || (MP_SIDE && lineCost(nl) == lineCost(L) && nl.lurd != L.lurd))) { L = nl; imp = true; MP_WINS++; if (MP_SIDE) break;
            n = L.P.box.size(); ex = M.exits(L.P); cut.assign(1, 0); for (int k : ex) if (k > 0) cut.push_back(min(k + 1, n)); cut.push_back(n);
            sort(cut.begin(), cut.end()); cut.erase(unique(cut.begin(), cut.end()), cut.end()); if (cut.size() < 2) break; }
    }
    return imp;
}

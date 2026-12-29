// Funkin' Wii U - an original C++/SDL2 engine for Friday Night Funkin' charts.
// Our own port: no Funkin' Crew code or assets are included in this repo.
// Game files (charts/audio/art) are supplied by the player on the SD card.
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

static const int W = 1280, H = 720;
static SDL_Renderer* R = nullptr;

struct Color { Uint8 r, g, b, a = 255; };
static void col(Color c) { SDL_SetRenderDrawColor(R, c.r, c.g, c.b, c.a); }
static void rect(int x, int y, int w, int h, Color c) {
    col(c); SDL_Rect q{x, y, w, h}; SDL_RenderFillRect(R, &q);
}
static void frame(int x, int y, int w, int h, Color c, int t = 3) {
    rect(x, y, w, t, c); rect(x, y + h - t, w, t, c);
    rect(x, y, t, h, c); rect(x + w - t, y, t, h, c);
}

// ---- tiny 3x5 bitmap font (rows of 3 bits) ----
static const std::map<char, const char*>& font() {
    static const std::map<char, const char*> f = {
        {'A',"010101111101101"},{'B',"110101110101110"},{'C',"011100100100011"},
        {'D',"110101101101110"},{'E',"111100110100111"},{'F',"111100110100100"},
        {'G',"011100101101011"},{'H',"101101111101101"},{'I',"111010010010111"},
        {'J',"001001001101010"},{'K',"101101110101101"},{'L',"100100100100111"},
        {'M',"101111111101101"},{'N',"101111111111101"},{'O',"010101101101010"},
        {'P',"110101110100100"},{'Q',"010101101010001"},{'R',"110101110101101"},
        {'S',"011100010001110"},{'T',"111010010010010"},{'U',"101101101101111"},
        {'V',"101101101101010"},{'W',"101101111111101"},{'X',"101101010101101"},
        {'Y',"101101010010010"},{'Z',"111001010100111"},{'0',"111101101101111"},
        {'1',"010110010010111"},{'2',"110001010100111"},{'3',"110001010001110"},
        {'4',"101101111001001"},{'5',"111100110001110"},{'6',"011100110101010"},
        {'7',"111001010010010"},{'8',"010101010101010"},{'9',"010101011001110"},
        {':',"000010000010000"},{'.',"000000000000010"},{'-',"000000111000000"},
        {'/',"001001010100100"},{'!',"010010010000010"},{'?',"110001010000010"},
        {'\'',"010010000000000"},{'+',"000010111010000"},{'%',"101001010100101"},
        {'(',"001010010010001"},{')',"100010010010100"},{'>',"100010001010100"},
        {'<',"001010100010001"},{'=',"000111000111000"},{',',"000000000010100"},
    };
    return f;
}
static int textW(const std::string& s, int scale) { return (int)s.size() * 4 * scale - scale; }
static void text(int x, int y, const std::string& s, int scale, Color c) {
    for (size_t i = 0; i < s.size(); i++) {
        char ch = s[i];
        if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
        auto it = font().find(ch);
        if (it == font().end()) continue;
        const char* g = it->second;
        for (int r = 0; r < 5; r++)
            for (int cc = 0; cc < 3; cc++)
                if (g[r * 3 + cc] == '1')
                    rect(x + (int)i * 4 * scale + cc * scale, y + r * scale, scale, scale, c);
    }
}
static void textC(int cx, int y, const std::string& s, int scale, Color c) {
    text(cx - textW(s, scale) / 2, y, s, scale, c);
}

// ---- chart ----
struct Note {
    double time = 0;      // ms
    int lane = 0;         // 0 left 1 down 2 up 3 right
    bool player = true;
    double sustain = 0;   // ms
    bool hit = false, missed = false, holding = false;
};
struct Song {
    std::string name, id;
    double bpm = 120;
    std::vector<Note> notes;
    double lengthMs = 60000;
    bool fromFile = false;
};

static std::string readFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) return "";
    std::stringstream ss; ss << in.rdbuf(); return ss.str();
}

// Legacy FNF chart: {"song":{"bpm":..,"notes":[{"mustHitSection":bool,
// "sectionNotes":[[time,lane,sustain],...]}, ...]}}
static bool parseLegacyChart(const std::string& js, Song& song) {
    if (js.empty()) return false;
    size_t bp = js.find("\"bpm\"");
    if (bp != std::string::npos) {
        size_t colon = js.find(':', bp);
        if (colon != std::string::npos) song.bpm = std::atof(js.c_str() + colon + 1);
    }
    size_t pos = 0;
    bool any = false;
    while (true) {
        size_t mh = js.find("\"mustHitSection\"", pos);
        size_t sn = js.find("\"sectionNotes\"", pos);
        if (sn == std::string::npos) break;
        bool mustHit = true;
        if (mh != std::string::npos && mh < sn) {
            size_t colon = js.find(':', mh);
            mustHit = js.compare(colon + 1, 5, " true") == 0 ||
                      js.find("true", colon) < js.find("false", colon);
        }
        size_t open = js.find('[', sn);
        if (open == std::string::npos) break;
        // walk the nested array, collecting numbers in triples
        std::vector<double> nums;
        int depth = 0; size_t i = open;
        for (; i < js.size(); i++) {
            char c = js[i];
            if (c == '[') depth++;
            else if (c == ']') { if (--depth == 0) break; }
            else if ((c >= '0' && c <= '9') || c == '-' || c == '.') {
                char* end = nullptr;
                double v = std::strtod(js.c_str() + i, &end);
                if (end && end != js.c_str() + i) { nums.push_back(v); i = end - js.c_str() - 1; }
            }
        }
        for (size_t k = 0; k + 2 < nums.size(); k += 3) {
            Note n;
            n.time = nums[k];
            int lane = (int)nums[k + 1];
            n.sustain = nums[k + 2];
            if (lane < 0 || lane > 7) continue;
            n.player = (lane < 4) == mustHit;
            n.lane = lane % 4;
            song.notes.push_back(n);
            any = true;
        }
        pos = i + 1;
    }
    if (!any) return false;
    std::sort(song.notes.begin(), song.notes.end(),
              [](const Note& a, const Note& b) { return a.time < b.time; });
    song.lengthMs = song.notes.back().time + 4000;
    song.fromFile = true;
    return true;
}


// V-Slice chart: {"notes":{"easy":[...],"normal":[...],"hard":[...]},
// "scrollSpeed":{...},"events":[...]} note = {"t":ms,"d":0-7,"l":sustainMs}
// d 0-3 opponent lanes, 4-7 player lanes (lane = d % 4).
static bool parseVSliceChart(const std::string& js, Song& song) {
    size_t notesPos = js.find("\"notes\"");
    if (notesPos == std::string::npos) return false;
    size_t diffPos = js.find("\"normal\"", notesPos);
    if (diffPos == std::string::npos) diffPos = js.find("\"hard\"", notesPos);
    if (diffPos == std::string::npos) diffPos = js.find("\"easy\"", notesPos);
    if (diffPos == std::string::npos) return false;
    size_t open = js.find('[', diffPos);
    if (open == std::string::npos) return false;
    int depth = 0; size_t i = open; bool any = false;
    for (; i < js.size(); i++) {
        char c = js[i];
        if (c == '[') depth++;
        else if (c == ']') { if (--depth == 0) break; }
        else if (c == '{' && depth == 1) {
            size_t close = js.find('}', i);
            if (close == std::string::npos) break;
            std::string obj = js.substr(i, close - i + 1);
            auto field = [&](const char* key, double& out) {
                size_t p = obj.find(key);
                if (p == std::string::npos) return false;
                size_t colon = obj.find(':', p);
                if (colon == std::string::npos) return false;
                out = std::atof(obj.c_str() + colon + 1);
                return true;
            };
            double t = 0, d = 0, l = 0;
            if (field("\"t\"", t) && field("\"d\"", d)) {
                field("\"l\"", l);
                int dir = (int)d;
                if (dir >= 0 && dir <= 7) {
                    Note n; n.time = t; n.lane = dir % 4;
                    n.player = dir >= 4; n.sustain = l;
                    song.notes.push_back(n); any = true;
                }
            }
            i = close;
        }
    }
    if (!any) return false;
    std::sort(song.notes.begin(), song.notes.end(),
              [](const Note& a, const Note& b) { return a.time < b.time; });
    song.lengthMs = song.notes.back().time + 4000;
    song.fromFile = true;
    return true;
}

// Built-in demo chart so the engine is playable with zero game files.
static Song demoSong(const std::string& name, const std::string& id, double bpm, int seed) {
    Song s; s.name = name; s.id = id; s.bpm = bpm;
    double beat = 60000.0 / bpm;
    unsigned rng = seed * 2654435761u + 12345;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (rng >> 16) & 0x7fff; };
    int lane = 1;
    for (int bar = 0; bar < 24; bar++) {
        bool playerBar = (bar % 2 == 1);
        for (int step = 0; step < 8; step++) {
            if (rnd() % 100 < 38) continue;
            lane = std::max(0, std::min(3, lane + (int)(rnd() % 3) - 1));
            Note n;
            n.time = 2000 + (bar * 8 + step) * beat / 2;
            n.lane = lane;
            n.player = playerBar;
            if (step == 6 && rnd() % 100 < 40) n.sustain = beat;
            s.notes.push_back(n);
        }
    }
    s.lengthMs = 2000 + 24 * 4 * beat + 2000;
    return s;
}

static std::vector<Song> songList() {
    struct Def { const char* name; const char* id; double bpm; };
    static const Def defs[] = {
        {"BOPEEBO", "bopeebo", 100}, {"FRESH", "fresh", 120},
        {"DADBATTLE", "dadbattle", 180}, {"SPOOKEEZ", "spookeez", 150},
        {"SOUTH", "south", 180}, {"PICO", "pico", 150},
        {"PHILLY NICE", "philly", 175}, {"BLAMMED", "blammed", 165},
        {"SATIN PANTIES", "satin-panties", 110}, {"HIGH", "high", 145},
        {"MILF", "milf", 180}, {"COCOA", "cocoa", 130},
        {"EGGNOG", "eggnog", 150}, {"WINTER HORRORLAND", "winter-horrorland", 140},
        {"SENPAI", "senpai", 105}, {"ROSES", "roses", 105},
        {"THORNS", "thorns", 140}, {"UGH", "ugh", 160},
        {"GUNS", "guns", 160}, {"STRESS", "stress", 160},
    };
    std::vector<Song> out;
    int i = 0;
    for (auto& d : defs) out.push_back(demoSong(d.name, d.id, d.bpm, ++i));
    return out;
}

// Try to load a real chart from the SD card layout:
//   assets/data/<id>/<id>.json   (legacy)  or  <id>-hard.json etc.
static bool tryLoadChart(Song& song) {
    const char* roots[] = {"assets/data/", "sd:/wiiu/apps/funkin/assets/data/",
                           "/vol/content/assets/data/",
                           "sd:/wiiu/apps/funkin/assets/preload/data/",
                           "sd:/wiiu/apps/funkin/assets/week1/data/",
                           "sd:/wiiu/apps/funkin/assets/week2/data/",
                           "sd:/wiiu/apps/funkin/assets/week3/data/",
                           "sd:/wiiu/apps/funkin/assets/week4/data/",
                           "sd:/wiiu/apps/funkin/assets/week5/data/",
                           "sd:/wiiu/apps/funkin/assets/week6/data/",
                           "sd:/wiiu/apps/funkin/assets/week7/data/",
                           "sd:/wiiu/apps/funkin/assets/weekend/data/"};
    for (const char* root : roots) {
        std::string base = std::string(root) + song.id + "/" + song.id;
        for (const char* suf : {".json", "-hard.json", "-normal.json", "-easy.json"}) {
            Song probe = song; probe.notes.clear();
            if (parseLegacyChart(readFile(base + suf), probe)) { song = probe; return true; }
        }
        // V-Slice: assets/data/songs/<id>/<id>-chart.json
        Song probe = song; probe.notes.clear();
        std::string vs = std::string(root) + "songs/" + song.id + "/" + song.id + "-chart.json";
        if (parseVSliceChart(readFile(vs), probe)) { song = probe; return true; }
    }
    return false;
}

// ---- audio: synth backing track until real OGG playback lands ----
static volatile double g_songMs = -2000;
static volatile double g_bpm = 120;
static volatile bool g_playing = false;
static SDL_AudioDeviceID g_audio = 0;
// Real song audio (player-supplied OGGs), when present on the SD card.
static Mix_Music* g_inst = nullptr;
static Mix_Chunk* g_voices = nullptr;
static Mix_Chunk* g_voicesOpp = nullptr;
static bool g_realAudio = false;
static bool g_audioStarted = false;
static std::string findSongFile(const std::string& id, const std::string& file) {
    const char* roots[] = {"assets/songs/", "sd:/wiiu/apps/funkin/assets/songs/",
                           "/vol/content/assets/songs/",
                           "sd:/wiiu/apps/funkin/assets/preload/songs/",
                           "sd:/wiiu/apps/funkin/assets/week1/songs/",
                           "sd:/wiiu/apps/funkin/assets/week2/songs/",
                           "sd:/wiiu/apps/funkin/assets/week3/songs/",
                           "sd:/wiiu/apps/funkin/assets/week4/songs/",
                           "sd:/wiiu/apps/funkin/assets/week5/songs/",
                           "sd:/wiiu/apps/funkin/assets/week6/songs/",
                           "sd:/wiiu/apps/funkin/assets/week7/songs/",
                           "sd:/wiiu/apps/funkin/assets/weekend/songs/"};
    for (const char* root : roots) {
        std::string p = std::string(root) + id + "/" + file;
        std::ifstream in(p);
        if (in) return p;
    }
    return "";
}

static void audioCb(void*, Uint8* stream, int len) {
    Sint16* out = (Sint16*)stream;
    int frames = len / 4;  // stereo 16-bit
    static double phase = 0;
    double ms = g_songMs;
    double beatMs = 60000.0 / g_bpm;
    for (int i = 0; i < frames; i++) {
        double t = ms + i * 1000.0 / 48000.0;
        double v = 0;
        if (g_playing && t >= 0) {
            double beatPos = std::fmod(t, beatMs) / beatMs;
            int beatIdx = (int)(t / beatMs);
            // kick-ish thump on the beat, hat tick off-beat, bass line
            if (beatPos < 0.18) v += std::sin(beatPos * 40.0) * (1 - beatPos / 0.18) * 0.5;
            double off = std::fmod(t + beatMs / 2, beatMs) / beatMs;
            if (off < 0.05) v += ((i * 1103515245) >> 8 & 1 ? 1 : -1) * (1 - off / 0.05) * 0.08;
            static const double bass[] = {55, 55, 65.4, 49};
            double f = bass[beatIdx % 4];
            phase += f / 48000.0;
            v += std::sin(phase * 6.2831853) * 0.16;
        }
        Sint16 s = (Sint16)(std::max(-1.0, std::min(1.0, v)) * 28000);
        out[i * 2] = s; out[i * 2 + 1] = s;
    }
}

// ---- drawing helpers ----
static const Color LANE_COL[4] = {{194,75,153},{18,255,5},{0,255,255},{249,57,63}};
static void arrow(int cx, int cy, int size, int lane, Color c, bool filled) {
    // lane: 0 left, 1 down, 2 up, 3 right. Drawn as head triangle + shaft.
    int s = size;
    for (int y = -s; y <= s; y++) {
        for (int x = -s; x <= s; x++) {
            int ax = x, ay = y;  // rotate into "up" space
            if (lane == 0) { ax = -y; ay = x; }
            if (lane == 1) { ax = -x; ay = -y; }
            if (lane == 3) { ax = y; ay = -x; }
            bool head = ay < 0 && std::abs(ax) <= (ay + s) * 1.0;
            bool shaft = ay >= 0 && std::abs(ax) <= s / 3;
            if (!head && !shaft) continue;
            if (!filled) {
                bool innerHead = ay < -s / 3 && std::abs(ax) <= (ay + s) * 0.55;
                bool innerShaft = ay >= 0 && std::abs(ax) <= s / 6 && ay < s * 2 / 3;
                if (innerHead || innerShaft) continue;
            }
            rect(cx + x, cy + y, 1, 1, c);
        }
    }
}

static void character(int cx, int groundY, int scale, Color body, Color skin,
                      int singLane, double bounce) {
    int bob = (int)(std::abs(std::sin(bounce)) * 10);
    int y = groundY - bob;
    rect(cx - 34 * scale / 2, y - 120 * scale / 2, 34 * scale / 2, 70 * scale / 2, body);      // torso/legs
    rect(cx - 30 * scale / 2, y - 175 * scale / 2, 30 * scale / 2, 55 * scale / 2, skin);      // head
    rect(cx - 30 * scale / 2, y - 185 * scale / 2, 30 * scale / 2, 14 * scale / 2, body);      // cap/hair
    int mx = cx + (singLane == 0 ? -46 : singLane == 3 ? 30 : -8) * scale / 2;
    int my = y - (singLane == 2 ? 170 : singLane == 1 ? 95 : 130) * scale / 2;
    if (singLane >= 0) rect(mx, my, 16 * scale / 2, 16 * scale / 2, skin);                     // mic hand
}

enum class State { Title, Menu, Play, Results };

struct Game {
    State state = State::Title;
    std::vector<Song> songs;
    int sel = 0;
    Song cur;
    double posMs = -2000, lastTick = 0;
    bool paused = false;
    int score = 0, combo = 0, maxCombo = 0, misses = 0;
    int sick = 0, good = 0, bad = 0, shit = 0;
    double health = 1.0;  // 0..2, start middle
    std::string judge;
    double judgeAt = -1e9;
    double flash[2][4] = {};
    bool held[4] = {};
    bool quit = false;

    void startSong() {
        cur = songs[sel];
        tryLoadChart(cur);
        for (auto& n : cur.notes) { n.hit = n.missed = n.holding = false; }
        posMs = -2000; paused = false;
        score = combo = maxCombo = misses = sick = good = bad = shit = 0;
        health = 1.0; judge.clear();
        g_bpm = cur.bpm; g_songMs = posMs;
        // Load real instrumental + vocals if the player supplied them.
        if (g_inst) { Mix_FreeMusic(g_inst); g_inst = nullptr; }
        if (g_voices) { Mix_FreeChunk(g_voices); g_voices = nullptr; }
        if (g_voicesOpp) { Mix_FreeChunk(g_voicesOpp); g_voicesOpp = nullptr; }
        g_realAudio = false; g_audioStarted = false;
        std::string instPath = findSongFile(cur.id, "Inst.ogg");
        if (!instPath.empty()) {
            g_inst = Mix_LoadMUS(instPath.c_str());
            for (const char* v : {"Voices.ogg", "Voices-bf.ogg", "Voices-player.ogg"}) {
                std::string voxPath = findSongFile(cur.id, v);
                if (!voxPath.empty()) { g_voices = Mix_LoadWAV(voxPath.c_str()); break; }
            }
            for (const char* v : {"Voices-opponent.ogg", "Voices-dad.ogg", "Voices-gf.ogg",
                                  "Voices-pico.ogg", "Voices-mom.ogg", "Voices-senpai.ogg",
                                  "Voices-spirit.ogg", "Voices-tankman.ogg", "Voices-skid.ogg"}) {
                std::string voxPath = findSongFile(cur.id, v);
                if (!voxPath.empty()) { g_voicesOpp = Mix_LoadWAV(voxPath.c_str()); break; }
            }
            g_realAudio = g_inst != nullptr;
        }
        g_playing = !g_realAudio;  // synth only when no real audio
        state = State::Play;
    }
    void endSong() {
        g_playing = false;
        Mix_HaltMusic(); Mix_HaltChannel(-1);
        state = State::Results;
    }

    void pressLane(int lane) {
        held[lane] = true;
        flash[1][lane] = posMs;
        Note* best = nullptr; double bestDt = 1e9;
        for (auto& n : cur.notes) {
            if (!n.player || n.hit || n.missed || n.lane != lane) continue;
            double dt = std::fabs(n.time - posMs);
            if (dt < bestDt) { bestDt = dt; best = &n; }
        }
        if (!best || bestDt > 180) return;  // ghost tap, no penalty (FNF style)
        best->hit = true;
        if (best->sustain > 0) best->holding = true;
        combo++; maxCombo = std::max(maxCombo, combo);
        if (bestDt <= 45) { judge = "SICK!"; sick++; score += 350; health += 0.04; }
        else if (bestDt <= 90) { judge = "GOOD"; good++; score += 200; health += 0.02; }
        else if (bestDt <= 135) { judge = "BAD"; bad++; score += 100; }
        else { judge = "SHIT"; shit++; score += 50; health -= 0.02; }
        judgeAt = posMs;
        health = std::min(2.0, health);
    }
    void releaseLane(int lane) { held[lane] = false; }

    void update(double dtMs) {
        if (state != State::Play || paused) return;
        posMs += dtMs;
        g_songMs = posMs;
        if (g_realAudio && !g_audioStarted && posMs >= 0) {
            g_audioStarted = true;
            Mix_PlayMusic(g_inst, 1);
            if (g_voices) Mix_PlayChannel(0, g_voices, 0);
            if (g_voicesOpp) Mix_PlayChannel(1, g_voicesOpp, 0);
        }
        for (auto& n : cur.notes) {
            if (!n.player && !n.hit && posMs >= n.time) {
                n.hit = true; flash[0][n.lane] = posMs;
            }
            if (n.player && n.holding) {
                if (held[n.lane] && posMs < n.time + n.sustain) {
                    score += (int)(dtMs * 0.25); health = std::min(2.0, health + dtMs * 0.00002);
                } else if (posMs >= n.time + n.sustain) n.holding = false;
                else if (!held[n.lane] && posMs > n.time + 120) {
                    n.holding = false; n.missed = true; misses++; combo = 0; health -= 0.06;
                }
            }
            if (n.player && !n.hit && !n.missed && posMs - n.time > 180) {
                n.missed = true; misses++; combo = 0; health -= 0.09;
                judge = "MISS"; judgeAt = posMs;
            }
        }
        if (health <= 0) { health = 0; endSong(); }
        if (posMs > cur.lengthMs) endSong();
    }
};

static void drawStage(double beatPhase, int singP, int singO) {
    rect(0, 0, W, H, {24, 16, 48});
    for (int i = 0; i < 40; i++)  // stage lights
        rect((i * 173) % W, (i * 97) % 260, 4, 4, {255, 240, 180});
    rect(0, 560, W, 160, {52, 32, 92});
    rect(0, 560, W, 6, {255, 209, 102});
    character(300, 560, 2, {90, 60, 160}, {240, 200, 170}, singO, beatPhase);   // opponent
    character(640, 545, 2, {220, 60, 90}, {240, 200, 170}, -1, beatPhase + 1);  // girlfriend
    character(980, 560, 2, {40, 160, 220}, {240, 200, 170}, singP, beatPhase);  // boyfriend
}

static void render(Game& g) {
    double now = SDL_GetTicks();
    if (g.state == State::Title) {
        drawStage(now / 300.0, -1, -1);
        textC(W / 2, 120, "FRIDAY NIGHT", 14, {255, 255, 255});
        textC(W / 2, 215, "FUNKIN'", 18, {255, 209, 102});
        textC(W / 2, 340, "WII U EDITION", 8, {0, 255, 255});
        if ((int)(now / 500) % 2 == 0)
            textC(W / 2, 470, "PRESS START / ENTER", 6, {255, 255, 255});
        textC(W / 2, 660, "UNOFFICIAL FAN PORT - BRING YOUR OWN GAME FILES", 3, {170, 170, 200});
    } else if (g.state == State::Menu) {
        rect(0, 0, W, H, {24, 16, 48});
        textC(W / 2, 50, "FREEPLAY", 10, {255, 209, 102});
        int first = std::max(0, std::min(g.sel - 5, (int)g.songs.size() - 11));
        for (int i = 0; i < 11 && first + i < (int)g.songs.size(); i++) {
            int idx = first + i;
            int y = 150 + i * 48;
            if (idx == g.sel) rect(240, y - 6, 800, 42, {255, 209, 102});
            textC(W / 2, y, g.songs[idx].name, 6,
                  idx == g.sel ? Color{24, 16, 48} : Color{255, 255, 255});
        }
        textC(W / 2, 680, "UP/DOWN SELECT - A/ENTER PLAY - B/ESC BACK", 3, {170, 170, 200});
    } else if (g.state == State::Play || g.state == State::Results) {
        double beatMs = 60000.0 / g.cur.bpm;
        int singP = -1, singO = -1;
        for (int l = 0; l < 4; l++) {
            if (g.posMs - g.flash[1][l] < 250) singP = l;
            if (g.posMs - g.flash[0][l] < 250) singO = l;
        }
        drawStage(g.posMs / beatMs * 3.14159, singP, singO);
        const int recY = 110, noteSize = 34;
        const double pxPerMs = 0.45;
        for (int side = 0; side < 2; side++) {
            int baseX = side == 0 ? 190 : 800;
            for (int l = 0; l < 4; l++) {
                int x = baseX + l * 110;
                bool lit = g.posMs - g.flash[side][l] < 150 || (side == 1 && g.held[l]);
                arrow(x, recY, noteSize, l, lit ? LANE_COL[l] : Color{120, 120, 140}, lit);
            }
        }
        for (auto& n : g.cur.notes) {
            double dt = n.time - g.posMs;
            if (dt < -300 || dt > 1600) continue;
            if (n.hit && !n.holding) continue;
            int baseX = n.player ? 800 : 190;
            int x = baseX + n.lane * 110;
            int y = recY + (int)(dt * pxPerMs);
            if (n.sustain > 0) {
                int tail = (int)(n.sustain * pxPerMs);
                Color tc = LANE_COL[n.lane]; tc.a = 160;
                SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
                rect(x - 10, y - tail, 20, tail, tc);
                SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_NONE);
            }
            arrow(x, y, noteSize, n.lane, n.missed ? Color{90, 90, 90} : LANE_COL[n.lane], true);
        }
        if (g.posMs < 0) {
            int count = 3 - (int)((g.posMs + 2000) / 500);
            if (count >= 0) textC(W / 2, 300, count == 0 ? "GO!" : std::to_string(count), 16, {255, 255, 255});
        }
        if (g.posMs - g.judgeAt < 600 && !g.judge.empty()) {
            textC(980, 300, g.judge, 8, {255, 209, 102});
            if (g.combo > 1) textC(980, 360, std::to_string(g.combo) + " COMBO", 5, {255, 255, 255});
        }
        // health bar
        frame(340, 640, 600, 26, {255, 255, 255}, 3);
        rect(343, 643, (int)(594 * g.health / 2), 20,
             g.health > 0.7 ? Color{18, 255, 5} : Color{249, 57, 63});
        text(40, 640, "SCORE " + std::to_string(g.score), 5, {255, 255, 255});
        text(40, 680, "MISSES " + std::to_string(g.misses), 4, {200, 200, 220});
        textC(W / 2, 24, g.cur.name + (g_realAudio ? "" : " (DEMO)"), 4, {200, 200, 220});
        if (g.paused) {
            rect(0, 0, W, H, {0, 0, 0, 160});
            textC(W / 2, 320, "PAUSED", 12, {255, 255, 255});
            textC(W / 2, 420, "START RESUME - B QUIT SONG", 5, {200, 200, 220});
        }
        if (g.state == State::Results) {
            rect(0, 0, W, H, {0, 0, 0, 190});
            bool dead = g.health <= 0;
            textC(W / 2, 140, dead ? "GAME OVER" : "SONG CLEAR!", 12,
                  dead ? Color{249, 57, 63} : Color{255, 209, 102});
            int total = g.sick + g.good + g.bad + g.shit + g.misses;
            double acc = total ? 100.0 * (g.sick + g.good * 0.75 + g.bad * 0.5) / total : 0;
            char buf[64];
            std::snprintf(buf, sizeof buf, "ACCURACY %.1f%%", acc);
            textC(W / 2, 260, buf, 7, {255, 255, 255});
            textC(W / 2, 330, "SCORE " + std::to_string(g.score), 7, {255, 255, 255});
            textC(W / 2, 395, "MAX COMBO " + std::to_string(g.maxCombo), 6, {255, 255, 255});
            textC(W / 2, 460, "SICK " + std::to_string(g.sick) + " GOOD " + std::to_string(g.good) +
                              " BAD " + std::to_string(g.bad) + " MISS " + std::to_string(g.misses),
                  5, {200, 200, 220});
            textC(W / 2, 580, "A/ENTER - BACK TO FREEPLAY", 5, {170, 170, 200});
        }
    }
    SDL_RenderPresent(R);
}

int main(int, char**) {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER);
    SDL_Window* win = SDL_CreateWindow("Funkin' Wii U", SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED, W, H, 0);
    R = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!R) R = SDL_CreateRenderer(win, -1, 0);
    SDL_RenderSetLogicalSize(R, W, H);
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i)) SDL_GameControllerOpen(i);

    SDL_AudioSpec want{}, have{};
    want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2;
    want.samples = 1024; want.callback = audioCb;
    g_audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (g_audio) SDL_PauseAudioDevice(g_audio, 0);
    Mix_OpenAudio(48000, AUDIO_S16SYS, 2, 2048);
    Mix_Init(MIX_INIT_OGG);

    Game g;
    g.songs = songList();
    double last = SDL_GetTicks();

    auto laneKey = [](SDL_Keycode k) {
        switch (k) {
            case SDLK_LEFT: case SDLK_d: return 0;
            case SDLK_DOWN: case SDLK_f: return 1;
            case SDLK_UP: case SDLK_j: return 2;
            case SDLK_RIGHT: case SDLK_k: return 3;
            default: return -1;
        }
    };
    auto laneBtn = [](int b) {
        switch (b) {
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: case SDL_CONTROLLER_BUTTON_Y: return 0;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: case SDL_CONTROLLER_BUTTON_A: return 1;
            case SDL_CONTROLLER_BUTTON_DPAD_UP: case SDL_CONTROLLER_BUTTON_X: return 2;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: case SDL_CONTROLLER_BUTTON_B: return 3;
            default: return -1;
        }
    };

    while (!g.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) g.quit = true;
            bool down = e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN;
            bool up = e.type == SDL_KEYUP || e.type == SDL_CONTROLLERBUTTONUP;
            if (!down && !up) continue;
            if (e.type == SDL_KEYDOWN && e.key.repeat) continue;
            int lane = e.type == SDL_KEYDOWN || e.type == SDL_KEYUP
                           ? laneKey(e.key.keysym.sym) : laneBtn(e.cbutton.button);
            bool confirm = (e.type == SDL_KEYDOWN &&
                            (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_SPACE)) ||
                           (e.type == SDL_CONTROLLERBUTTONDOWN &&
                            (e.cbutton.button == SDL_CONTROLLER_BUTTON_A ||
                             e.cbutton.button == SDL_CONTROLLER_BUTTON_START));
            bool back = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) ||
                        (e.type == SDL_CONTROLLERBUTTONDOWN &&
                         e.cbutton.button == SDL_CONTROLLER_BUTTON_B);
            bool pauseBtn = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_p) ||
                            (e.type == SDL_CONTROLLERBUTTONDOWN &&
                             e.cbutton.button == SDL_CONTROLLER_BUTTON_START);
            bool navUp = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_UP) ||
                         (e.type == SDL_CONTROLLERBUTTONDOWN &&
                          e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_UP);
            bool navDown = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_DOWN) ||
                           (e.type == SDL_CONTROLLERBUTTONDOWN &&
                            e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN);

            if (g.state == State::Play) {
                if (pauseBtn && down) {
                    g.paused = !g.paused;
                    if (g.paused) { Mix_PauseMusic(); Mix_Pause(-1); }
                    else { Mix_ResumeMusic(); Mix_Resume(-1); }
                }
                else if (g.paused && back && down) {
                    g_playing = false; Mix_HaltMusic(); Mix_HaltChannel(-1);
                    g.state = State::Menu;
                }
                else if (!g.paused && lane >= 0) {
                    if (down) g.pressLane(lane); else g.releaseLane(lane);
                }
            } else if (down) {
                if (g.state == State::Title && confirm) g.state = State::Menu;
                else if (g.state == State::Menu) {
                    if (navUp) g.sel = (g.sel + (int)g.songs.size() - 1) % (int)g.songs.size();
                    else if (navDown) g.sel = (g.sel + 1) % (int)g.songs.size();
                    else if (confirm) g.startSong();
                    else if (back) g.state = State::Title;
                } else if (g.state == State::Results && (confirm || back)) g.state = State::Menu;
            }
        }
        double now = SDL_GetTicks();
        g.update(now - last);
        last = now;
        render(g);
        SDL_Delay(1);
    }
    Mix_CloseAudio();
    if (g_audio) SDL_CloseAudioDevice(g_audio);
    SDL_DestroyRenderer(R);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

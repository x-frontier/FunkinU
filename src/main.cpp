// Funkin' Wii U - an original C++/SDL2 engine for Friday Night Funkin' charts.
// Our own port: no Funkin' Crew code or assets are included in this repo.
// Game files (charts/audio/art) are supplied by the player on the SD card.
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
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
// Asset roots. On Wii U the SD card is NOT "sd:/" (that is the Wii prefix);
// wut mounts it at /vol/external01 (also reachable as fs:/vol/external01).
// Search every plausible spot the player may have dropped the assets folder,
// so a correct copy is found even if it is one folder off from the docs.
static bool fileExists(const std::string& p){ std::ifstream f(p); return f.good(); }
static const std::vector<std::string>& assetBases(){
    static const std::vector<std::string> bases = {
        "/vol/external01/wiiu/apps/funkin/assets/",
        "fs:/vol/external01/wiiu/apps/funkin/assets/",
        "sd:/wiiu/apps/funkin/assets/",
        "/vol/external01/wiiu/apps/FunkinU/assets/",
        "fs:/vol/external01/wiiu/apps/FunkinU/assets/",
        "/vol/external01/wiiu/apps/assets/",
        "fs:/vol/external01/wiiu/apps/assets/",
        "/vol/external01/assets/",
        "fs:/vol/external01/assets/",
        "assets/",
        "/vol/content/assets/",
        "fs:/vol/content/assets/",
    };
    return bases;
}
static const char* const* assetLibs(int& n){
    static const char* libs[]={"","preload/","shared/","week1/","week2/","week3/","week4/","week5/","week6/","week7/","weekend/"};
    n = (int)(sizeof(libs)/sizeof(libs[0])); return libs;
}
// Find rel (e.g. "images/characters/BOYFRIEND.png") under any base+library.
static std::string findInAssets(const std::string& rel){
    int n; const char* const* libs = assetLibs(n);
    for(auto& base: assetBases()) for(int i=0;i<n;i++){
        std::string p = base + libs[i] + rel;
        if(fileExists(p)) return p;
    }
    return "";
}
// Boot diagnostic: which of the real-game pieces can we actually see?
// Shown on the title screen so demo fallback is never silent again.
struct AssetStatus{ bool checked=false; int found=0; int total=6; std::string base; };
static AssetStatus g_assetStatus;
static const AssetStatus& assetStatus(){
    if(g_assetStatus.checked) return g_assetStatus;
    g_assetStatus.checked = true;
    const char* probes[] = {
        "data/songs/bopeebo/bopeebo-chart.json",
        "songs/bopeebo/Inst.ogg",
        "images/characters/BOYFRIEND.png",
        "images/NOTE_assets.png",
        "images/stageback.png",
        "fonts/vcr.ttf",
    };
    const char* alts[] = {
        "data/bopeebo/bopeebo.json",
        "songs/bopeebo/Inst.ogg",
        "images/BOYFRIEND.png",
        "images/characters/NOTE_assets.png",
        "images/stage/stageback.png",
        "fonts/vcr.ttf",
    };
    for(int i=0;i<g_assetStatus.total;i++){
        std::string hit = findInAssets(probes[i]);
        if(hit.empty()) hit = findInAssets(alts[i]);
        if(!hit.empty()){
            g_assetStatus.found++;
            if(g_assetStatus.base.empty()){
                for(auto& b: assetBases()) if(hit.rfind(b,0)==0){ g_assetStatus.base=b; break; }
            }
        }
    }
    return g_assetStatus;
}
// Real game font (VCR OSD Mono from player assets) with bitmap fallback.
static TTF_Font* g_ttf = nullptr;
static bool g_ttfTried = false;
static std::map<std::string,SDL_Texture*> g_textCache;
static bool drawTtfText(int x,int y,const std::string& s,int scale,Color c){
    if(!g_ttfTried){ g_ttfTried=true; TTF_Init();
        std::string p = findInAssets("fonts/vcr.ttf");
        if(!p.empty()) g_ttf=TTF_OpenFont(p.c_str(),32);
    }
    if(!g_ttf) return false;
    std::string key=s+"|"+std::to_string(scale)+"|"+std::to_string(c.r)+","+std::to_string(c.g)+","+std::to_string(c.b);
    auto it=g_textCache.find(key);
    SDL_Texture* tex=nullptr;
    if(it!=g_textCache.end()) tex=it->second;
    else {
        SDL_Color sc{c.r,c.g,c.b,255};
        SDL_Surface* surf=TTF_RenderText_Solid(g_ttf,s.c_str(),sc);
        if(!surf) return false;
        tex=SDL_CreateTextureFromSurface(R,surf); SDL_FreeSurface(surf);
        if(g_textCache.size()>400) g_textCache.clear();
        g_textCache[key]=tex;
    }
    if(!tex) return false;
    int tw=0,th=0; SDL_QueryTexture(tex,nullptr,nullptr,&tw,&th);
    double k=(7.0*scale)/32.0;
    SDL_Rect dst{x,y,(int)(tw*k),(int)(th*k)};
    SDL_RenderCopy(R,tex,nullptr,&dst);
    return true;
}
static void text(int x, int y, const std::string& s, int scale, Color c) {
    if(drawTtfText(x,y,s,scale,c)) return;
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
    std::string name, id, opponent = "dad";
    double scroll = 1.0;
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
static bool parseVSliceChart(const std::string& js, Song& song, int diff = 1) {
    size_t notesPos = js.find("\"notes\"");
    if (notesPos == std::string::npos) return false;
    const char* diffNames[3] = {"\"easy\"", "\"normal\"", "\"hard\""};
    size_t diffPos = js.find(diffNames[diff], notesPos);
    if (diffPos == std::string::npos) diffPos = js.find("\"normal\"", notesPos);
    if (diffPos == std::string::npos) diffPos = js.find("\"hard\"", notesPos);
    if (diffPos == std::string::npos) diffPos = js.find("\"easy\"", notesPos);
    size_t sp = js.find("\"scrollSpeed\"");
    if (sp != std::string::npos) {
        size_t dp = js.find(diffNames[diff], sp);
        if (dp != std::string::npos) {
            size_t colon = js.find(':', dp);
            if (colon != std::string::npos) song.scroll = std::atof(js.c_str() + colon + 1);
        }
    }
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
    struct Def { const char* name; const char* id; double bpm; const char* opp; };
    static const Def defs[] = {
        {"BOPEEBO", "bopeebo", 100, "dad"}, {"FRESH", "fresh", 120, "dad"},
        {"DADBATTLE", "dadbattle", 180, "dad"}, {"SPOOKEEZ", "spookeez", 150, "spooky"},
        {"SOUTH", "south", 180, "spooky"}, {"PICO", "pico", 150, "pico"},
        {"PHILLY NICE", "philly", 175, "pico"}, {"BLAMMED", "blammed", 165, "pico"},
        {"SATIN PANTIES", "satin-panties", 110, "mom"}, {"HIGH", "high", 145, "mom"},
        {"MILF", "milf", 180, "mom"}, {"COCOA", "cocoa", 130, "parents"},
        {"EGGNOG", "eggnog", 150, "parents"}, {"WINTER HORRORLAND", "winter-horrorland", 140, "monster"},
        {"SENPAI", "senpai", 105, "senpai"}, {"ROSES", "roses", 105, "senpai"},
        {"THORNS", "thorns", 140, "spirit"}, {"UGH", "ugh", 160, "tankman"},
        {"GUNS", "guns", 160, "tankman"}, {"STRESS", "stress", 160, "tankman"},
        {"DARNELL", "darnell", 145, "darnell"}, {"LIT UP", "lit-up", 145, "darnell"},
        {"2HOT", "2hot", 145, "nene"},
    };
    std::vector<Song> out;
    int i = 0;
    for (auto& d : defs) { Song sg = demoSong(d.name, d.id, d.bpm, ++i); sg.opponent = d.opp; out.push_back(sg); }
    return out;
}

// Try to load a real chart from the SD card layout:
//   assets/data/<id>/<id>.json   (legacy)  or  <id>-hard.json etc.
static bool tryLoadChart(Song& song, int diff = 1) {
    std::vector<std::string> roots;
    { int ln; const char* const* libs = assetLibs(ln);
      for(auto& b: assetBases()) for(int i=0;i<ln;i++) roots.push_back(b + libs[i] + "data/"); }
    for (const std::string& rootStr : roots) { const char* root = rootStr.c_str();
        std::string base = std::string(root) + song.id + "/" + song.id;
        const char* sufs[3][4] = {{"-easy.json",".json","-normal.json","-hard.json"},
                                   {".json","-normal.json","-hard.json","-easy.json"},
                                   {"-hard.json",".json","-normal.json","-easy.json"}};
        for (const char* suf : sufs[diff]) {
            Song probe = song; probe.notes.clear();
            if (parseLegacyChart(readFile(base + suf), probe)) { song = probe; return true; }
        }
        // V-Slice: assets/data/songs/<id>/<id>-chart.json
        Song probe = song; probe.notes.clear();
        std::string vs = std::string(root) + "songs/" + song.id + "/" + song.id + "-chart.json";
        if (parseVSliceChart(readFile(vs), probe, diff)) { song = probe; return true; }
    }
    return false;
}

// ---- audio: synth backing track until real OGG playback lands ----
static volatile double g_songMs = -2000;
static volatile double g_bpm = 120;
static std::string g_opponent = "dad";
static volatile bool g_playing = false;
static SDL_AudioDeviceID g_audio = 0;
// Real song audio (player-supplied OGGs), when present on the SD card.
static Mix_Music* g_inst = nullptr;
static Mix_Chunk* g_voices = nullptr;
static Mix_Chunk* g_voicesOpp = nullptr;
static bool g_realAudio = false;
static bool g_audioStarted = false;
static std::string findSongFile(const std::string& id, const std::string& file) {
    std::vector<std::string> roots;
    { int ln; const char* const* libs = assetLibs(ln);
      for(auto& b: assetBases()) for(int i=0;i<ln;i++) roots.push_back(b + libs[i] + "songs/"); }
    for (const std::string& rootStr : roots) { const char* root = rootStr.c_str();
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
    int diff = 1;
    double offsetMs = 0;                 // 0 easy, 1 normal, 2 hard
    bool storyMode = false;
    int weekSel = 0, storyIdx = 0;
    std::map<std::string,int> best;
    void loadBest() {
        for (const char* p : {"/vol/external01/wiiu/apps/funkin/scores.txt", "fs:/vol/external01/wiiu/apps/funkin/scores.txt", "sd:/wiiu/apps/funkin/scores.txt", "scores.txt"}) {
            std::ifstream in(p); std::string id; int sc;
            while (in >> id >> sc) best[id] = sc;
            if (!best.empty()) return;
        }
    }
    void saveBest() {
        for (const char* p : {"/vol/external01/wiiu/apps/funkin/scores.txt", "fs:/vol/external01/wiiu/apps/funkin/scores.txt", "sd:/wiiu/apps/funkin/scores.txt", "scores.txt"}) {
            std::ofstream out(p);
            if (!out) continue;
            for (auto& kv : best) out << kv.first << " " << kv.second << "\n";
            return;
        }
    }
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
        tryLoadChart(cur, diff);
        for (auto& n : cur.notes) { n.hit = n.missed = n.holding = false; }
        posMs = -2000; paused = false;
        score = combo = maxCombo = misses = sick = good = bad = shit = 0;
        health = 1.0; judge.clear();
        g_opponent = cur.opponent; g_bpm = cur.bpm; g_songMs = posMs;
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
        if (score > best[cur.id]) { best[cur.id] = score; saveBest(); }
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
            double dt = std::fabs(n.time - (posMs + offsetMs));
            if (dt < bestDt) { bestDt = dt; best = &n; }
        }
        if (!best || bestDt > 180) return;  // ghost tap, no penalty (FNF style)
        best->hit = true; Mix_Volume(0, MIX_MAX_VOLUME);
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
            if (n.player && !n.hit && !n.missed && posMs + offsetMs - n.time > 180) {
                n.missed = true; misses++; combo = 0; health -= 0.09; Mix_Volume(0, 0);
                judge = "MISS"; judgeAt = posMs;
            }
        }
        if (health <= 0) { health = 0; endSong(); }
        if (posMs > cur.lengthMs) endSong();
    }
};


// ---- Sparrow atlas sprites (player-supplied art from SD card) ----
struct AFrame { std::string name; int x,y,w,h,fx,fy,fw,fh; };
struct Atlas { SDL_Texture* tex=nullptr; std::vector<AFrame> frames; bool tried=false; };
static Atlas g_bf, g_dad, g_gf, g_notes;
static std::map<std::string,Atlas> g_oppAtlases;
static double g_nowMs = 0;
static std::string lowerStr(std::string v){ for(char&c:v) c=tolower((unsigned char)c); return v; }
static int xmlAttrInt(const std::string& tag,const char* key,int dflt){
    std::string k=std::string(key)+"=\""; size_t p=tag.find(k);
    if(p==std::string::npos) return dflt; return std::atoi(tag.c_str()+p+k.size());
}
static void loadAtlas(Atlas& a, const std::vector<std::string>& names){
    if(a.tried) return; a.tried=true;
    int ln; const char* const* libs = assetLibs(ln);
    for(auto& base:assetBases()) for(int li=0;li<ln;li++) for(auto& nm:names) for(const char* sub:{"images/characters/","images/"}){ const char* lib=libs[li];
        std::string png=std::string(base)+lib+sub+nm+".png";
        std::string xml=std::string(base)+lib+sub+nm+".xml";
        if(!fileExists(png)||!fileExists(xml)) continue;
        a.tex=IMG_LoadTexture(R,png.c_str());
        if(!a.tex) continue;
        std::ifstream in(xml); std::stringstream ss; ss<<in.rdbuf();
        std::string doc=ss.str(); size_t p=0;
        while((p=doc.find("<SubTexture",p))!=std::string::npos){
            size_t e=doc.find('>',p); if(e==std::string::npos) break;
            std::string tag=doc.substr(p,e-p); p=e;
            size_t np=tag.find("name=\""); if(np==std::string::npos) continue;
            size_t ne=tag.find('"',np+6); if(ne==std::string::npos) continue;
            AFrame f; f.name=tag.substr(np+6,ne-np-6);
            f.x=xmlAttrInt(tag,"x",0); f.y=xmlAttrInt(tag,"y",0);
            f.w=xmlAttrInt(tag,"width",0); f.h=xmlAttrInt(tag,"height",0);
            f.fx=xmlAttrInt(tag,"frameX",0); f.fy=xmlAttrInt(tag,"frameY",0);
            f.fw=xmlAttrInt(tag,"frameWidth",f.w); f.fh=xmlAttrInt(tag,"frameHeight",f.h);
            if(f.w>0&&f.h>0) a.frames.push_back(f);
        }
        if(!a.frames.empty()) return;
        SDL_DestroyTexture(a.tex); a.tex=nullptr;
    }
}
static bool drawAtlas(Atlas& a,const std::vector<std::string>& prefixes,int cx,int groundY,int targetH){
    if(!a.tex) return false;
    std::vector<const AFrame*> sel;
    for(auto& pre:prefixes){
        sel.clear();
        std::string lp=lowerStr(pre);
        for(auto& f:a.frames) if(lowerStr(f.name).rfind(lp,0)==0) sel.push_back(&f);
        if(!sel.empty()) break;
    }
    if(sel.empty()) return false;
    std::sort(sel.begin(),sel.end(),[](const AFrame* x,const AFrame* y){return x->name<y->name;});
    int idx=(int)(g_nowMs/1000.0*24.0)%(int)sel.size();
    const AFrame& f=*sel[idx];
    double scale=(double)targetH/std::max(1,f.fh);
    SDL_Rect src{f.x,f.y,f.w,f.h};
    SDL_Rect dst{cx-(int)(f.fw*scale/2)-(int)(f.fx*scale),groundY-(int)(f.fh*scale)-(int)(f.fy*scale),
                 (int)(f.w*scale),(int)(f.h*scale)};
    SDL_RenderCopy(R,a.tex,&src,&dst);
    return true;
}
static const char* DIRN[4]={"LEFT","DOWN","UP","RIGHT"};
static bool drawNoteSprite(int lane,int cx,int cy,int size,bool receptor,bool lit){
    loadAtlas(g_notes,{"NOTE_assets","note_assets"});
    if(!g_notes.tex) return false;
    std::vector<std::string> pres;
    if(receptor && lit) pres={std::string(DIRN[lane])+" confirm", std::string("arrow")+DIRN[lane]};
    else if(receptor) pres={std::string(DIRN[lane])+" static","arrow static",std::string("arrow")+DIRN[lane]};
    else pres={std::string("arrow")+DIRN[lane]};
    for(auto& pre:pres){
        std::string lp=lowerStr(pre);
        for(auto& f:g_notes.frames){
            if(lowerStr(f.name).rfind(lp,0)!=0) continue;
            SDL_Rect src{f.x,f.y,f.w,f.h};
            SDL_Rect dst{cx-size,cy-size,size*2,size*2};
            if(receptor && !lit) SDL_SetTextureAlphaMod(g_notes.tex,140);
            SDL_RenderCopy(R,g_notes.tex,&src,&dst);
            SDL_SetTextureAlphaMod(g_notes.tex,255);
            return true;
        }
    }
    return false;
}

static std::map<std::string,SDL_Texture*> g_stageTex;
static bool g_stageTried = false;
static SDL_Texture* loadStageTex(const std::vector<std::string>& names){
    int ln; const char* const* libs = assetLibs(ln);
    for(auto& base:assetBases()) for(int li=0;li<ln;li++) for(auto& nm:names){ const char* lib=libs[li];
        std::string p=std::string(base)+lib+"images/"+nm+".png";
        if(fileExists(p)){ SDL_Texture* t=IMG_LoadTexture(R,p.c_str()); if(t) return t; }
    }
    return nullptr;
}
static void drawStageBg(){
    // Per-week stage art, keyed by opponent; Week 1 stage as fallback.
    static const std::map<std::string,std::vector<std::vector<std::string>>> stages = {
        {"dad",{{"stageback","stage/stageback"},{"stagefront","stage/stagefront"},{"stagecurtains","stage/stagecurtains"}}},
        {"spooky",{{"halloween_bg","spooky/halloween_bg"}}},
        {"pico",{{"philly/sky"},{"philly/city"},{"philly/street"}}},
        {"mom",{{"limo/limoSunset"},{"limo/bgLimo"}}},
        {"parents",{{"christmas/bgWalls"},{"christmas/bgEscalator"},{"christmas/christmasTree"}}},
        {"monster",{{"christmas/bgWalls"},{"christmas/evilBG"}}},
        {"senpai",{{"weeb/weebSky"},{"weeb/weebSchool"},{"weeb/weebStreet"}}},
        {"spirit",{{"weeb/weebSky"},{"weeb/weebSchool"}}},
        {"tankman",{{"tankman/tankSky"},{"tankman/tankGround"}}},
        {"darnell",{{"philly/sky"},{"philly/city"},{"philly/street"}}},
        {"nene",{{"philly/sky"},{"philly/city"},{"philly/street"}}},
    };
    auto it=stages.find(g_opponent);
    if(it==stages.end()) it=stages.find("dad");
    std::string key=g_opponent;
    if(!g_stageTex.count(key+"0")){
        int i=0;
        for(auto& layer:it->second) g_stageTex[key+std::to_string(i++)]=loadStageTex(layer);
        if(!g_stageTex[key+"0"] && key!="dad"){
            int j=0;
            for(auto& layer:stages.at("dad")) g_stageTex[key+std::to_string(j++)]=loadStageTex(layer);
        }
    }
    for(int i=0;;i++){
        auto t=g_stageTex.find(key+std::to_string(i));
        if(t==g_stageTex.end()) break;
        if(t->second){ SDL_Rect d{0,0,W,H}; SDL_RenderCopy(R,t->second,nullptr,&d); }
    }
}
// Menu music + UI sounds from player-supplied assets.
static Mix_Music* g_menuMusic = nullptr;
static bool g_menuTried = false, g_menuPlaying = false;
static std::map<std::string,Mix_Chunk*> g_sfx;
static std::string findAssetFile(const std::string& rel){
    int ln; const char* const* libs = assetLibs(ln);
    for(auto& base:assetBases()) for(int li=0;li<ln;li++){
        std::string p=base+libs[li]+rel;
        if(fileExists(p)) return p;
    }
    return "";
}
static void playSfx(const std::string& name){
    auto it=g_sfx.find(name);
    if(it==g_sfx.end()){
        std::string p=findAssetFile("sounds/"+name+".ogg");
        g_sfx[name]=p.empty()?nullptr:Mix_LoadWAV(p.c_str());
        it=g_sfx.find(name);
    }
    if(it->second) Mix_PlayChannel(7,it->second,0);
}
static void menuMusic(bool on){
    if(on && !g_menuPlaying){
        if(!g_menuTried){ g_menuTried=true;
            std::string p=findAssetFile("music/freakyMenu.ogg");
            if(!p.empty()) g_menuMusic=Mix_LoadMUS(p.c_str());
        }
        if(g_menuMusic && !Mix_PlayingMusic()){ Mix_PlayMusic(g_menuMusic,-1); g_menuPlaying=true; }
    } else if(!on && g_menuPlaying){ Mix_HaltMusic(); g_menuPlaying=false; }
}
static void drawStage(double beatPhase, int singP, int singO) {
    rect(0, 0, W, H, {24, 16, 48});
    drawStageBg();
    for (int i = 0; i < 40; i++)  // stage lights
        rect((i * 173) % W, (i * 97) % 260, 4, 4, {255, 240, 180});
    rect(0, 560, W, 160, {52, 32, 92});
    rect(0, 560, W, 6, {255, 209, 102});
    loadAtlas(g_bf,{"BOYFRIEND","bf","BF"});
    struct OppDef{const char* id; std::vector<std::string> files; std::vector<std::string> idle; std::vector<std::string> sing;};
    static const std::vector<OppDef> oppDefs = {
        {"dad",{"DADDY_DEAREST","dad"},{"Dad idle dance","Dad idle"},{"Dad sing "}},
        {"spooky",{"spooky_kids_assets","SPOOKY_KIDS"},{"spooky dance idle","spooky idle"},{"spooky sing "}},
        {"pico",{"Pico_FNF_assetss","Pico"},{"Pico Idle Dance","Pico idle"},{"Pico NOTE ","Pico sing "}},
        {"mom",{"MOM","mom"},{"Mom Idle","Mom idle dance"},{"Mom sing "}},
        {"parents",{"parentsChill","parents"},{"Dad Christmas Idle","Parents Idle"},{"Dad Christmas sing ","Parents sing "}},
        {"monster",{"Monster_Assets","monster"},{"monster idle","Monster idle"},{"monster sing ","Monster sing "}},
        {"senpai",{"senpai","SENPAI"},{"Senpai Idle","senpai idle"},{"SENPAI NOTE ","Senpai sing "}},
        {"spirit",{"spirit","SPIRIT"},{"Spirit Idle","spirit idle"},{"Spirit sing ","SPIRIT NOTE "}},
        {"tankman",{"tankmanCaptain","Tankman"},{"Tankman Idle","tankman idle"},{"Tankman sing "}},
        {"darnell",{"darnell","Darnell"},{"Darnell Idle","darnell idle"},{"Darnell sing "}},
        {"nene",{"nene","Nene"},{"Nene Idle","nene idle"},{"Nene sing "}},
    };
    const OppDef* od = &oppDefs[0];
    for (auto& d : oppDefs) if (g_opponent == d.id) od = &d;
    Atlas& oppAtlas = g_oppAtlases[od->id];
    loadAtlas(oppAtlas, od->files);
    loadAtlas(g_gf,{"GF_assets","gf","GF"});
    std::vector<std::string> dadPre;
    if (singO>=0) for (auto& p:od->sing) dadPre.push_back(p+DIRN[singO]);
    else dadPre = od->idle;
    if(!drawAtlas(oppAtlas,dadPre,300,560,400))
        character(300, 560, 2, {90, 60, 160}, {240, 200, 170}, singO, beatPhase);
    if(!drawAtlas(g_gf,{"GF Dancing Beat","GF idle"},640,545,320))
        character(640, 545, 2, {220, 60, 90}, {240, 200, 170}, -1, beatPhase + 1);
    std::vector<std::string> bfPre = singP>=0
        ? std::vector<std::string>{std::string("BF NOTE ")+DIRN[singP], std::string("BF sing ")+DIRN[singP]}
        : std::vector<std::string>{"BF idle dance","BF idle"};
    if(!drawAtlas(g_bf,bfPre,980,560,340))
        character(980, 560, 2, {40, 160, 220}, {240, 200, 170}, singP, beatPhase);
}

static void render(Game& g) {
    double now = SDL_GetTicks(); g_nowMs = now;
    menuMusic(g.state == State::Title || g.state == State::Menu);
    if (g.state == State::Title) {
        drawStage(now / 300.0, -1, -1);
        textC(W / 2, 120, "FRIDAY NIGHT", 14, {255, 255, 255});
        textC(W / 2, 215, "FUNKIN'", 18, {255, 209, 102});
        textC(W / 2, 340, "WII U EDITION", 8, {0, 255, 255});
        if ((int)(now / 500) % 2 == 0)
            textC(W / 2, 470, "PRESS START / ENTER", 6, {255, 255, 255});
        { const AssetStatus& as = assetStatus();
          if(as.found==0){
              rect(140, 540, 1000, 96, {90, 16, 16});
              frame(140, 540, 1000, 96, {255, 90, 90}, 3);
              textC(W/2, 556, "ASSETS NOT FOUND - DEMO MODE ONLY", 5, {255, 200, 200});
              textC(W/2, 596, "PUT ASSETS FOLDER IN SD:/WIIU/APPS/FUNKIN/ASSETS", 3, {255, 255, 255});
          } else {
              textC(W/2, 560, "REAL ASSETS FOUND " + std::to_string(as.found) + "/" + std::to_string(as.total), 4,
                    as.found==as.total ? Color{120,255,140} : Color{255,209,102});
              if(!as.base.empty()) textC(W/2, 596, as.base, 2, {170,170,200});
          } }
        textC(W / 2, 660, "UNOFFICIAL FAN PORT - BRING YOUR OWN GAME FILES", 3, {170, 170, 200});
    } else if (g.state == State::Menu) {
        rect(0, 0, W, H, {24, 16, 48});
        static const char* diffNames[3] = {"EASY","NORMAL","HARD"};
        static const char* weekNames[7] = {"WEEK 1 - DADDY DEAREST","WEEK 2 - SPOOKY MONTH","WEEK 3 - PICO","WEEK 4 - MOMMY MUST MURDER","WEEK 5 - RED SNOW","WEEK 6 - HATING SIMULATOR","WEEK 7 - TANKMAN"};
        textC(W / 2, 50, g.storyMode ? "STORY MODE" : "FREEPLAY", 10, {255, 209, 102});
        textC(W / 2, 105, std::string("< ") + diffNames[g.diff] + " >", 5, {0,255,255});
        if (g.storyMode) {
            for (int i = 0; i < 7; i++) {
                int y = 170 + i * 62;
                if (i == g.weekSel) rect(240, y - 8, 800, 48, {255, 209, 102});
                textC(W / 2, y, weekNames[i], 6, i == g.weekSel ? Color{24,16,48} : Color{255,255,255});
            }
            textC(W / 2, 660, "UP/DOWN WEEK - LEFT/RIGHT DIFFICULTY - A PLAY - B BACK", 3, {170,170,200});
            SDL_RenderPresent(R); return;
        }
        int first = std::max(0, std::min(g.sel - 5, (int)g.songs.size() - 11));
        for (int i = 0; i < 11 && first + i < (int)g.songs.size(); i++) {
            int idx = first + i;
            int y = 150 + i * 48;
            if (idx == g.sel) rect(240, y - 6, 800, 42, {255, 209, 102});
            auto bit = g.best.find(g.songs[idx].id);
            std::string label = g.songs[idx].name + (bit != g.best.end() && bit->second > 0 ? "  " + std::to_string(bit->second) : "");
            textC(W / 2, y, label, 6,
                  idx == g.sel ? Color{24, 16, 48} : Color{255, 255, 255});
        }
        textC(W / 2, 680, "UP/DOWN SONG - LEFT/RIGHT DIFFICULTY - Y STORY - L/R OFFSET " + std::to_string((int)g.offsetMs) + "MS - A PLAY", 3, {170, 170, 200});
    } else if (g.state == State::Play || g.state == State::Results) {
        double beatMs = 60000.0 / g.cur.bpm;
        int singP = -1, singO = -1;
        for (int l = 0; l < 4; l++) {
            if (g.posMs - g.flash[1][l] < 250) singP = l;
            if (g.posMs - g.flash[0][l] < 250) singO = l;
        }
        drawStage(g.posMs / beatMs * 3.14159, singP, singO);
        const int recY = 110, noteSize = 34;
        const double pxPerMs = 0.45 * std::max(0.5, std::min(2.5, g.cur.scroll));
        for (int side = 0; side < 2; side++) {
            int baseX = side == 0 ? 190 : 800;
            for (int l = 0; l < 4; l++) {
                int x = baseX + l * 110;
                bool lit = g.posMs - g.flash[side][l] < 150 || (side == 1 && g.held[l]);
                if (!drawNoteSprite(l, x, recY, noteSize, true, lit)) arrow(x, recY, noteSize, l, lit ? LANE_COL[l] : Color{120, 120, 140}, lit);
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
            if (n.missed || !drawNoteSprite(n.lane, x, y, noteSize, false, false)) arrow(x, y, noteSize, n.lane, n.missed ? Color{90, 90, 90} : LANE_COL[n.lane], true);
        }
        if (g.posMs - g.judgeAt < 220 && (g.judge == "SICK!" || g.judge == "GOOD")) {
            int rr = 30 + (int)((g.posMs - g.judgeAt) / 220.0 * 46);
            for (int l = 0; l < 4; l++) if (g.posMs - g.flash[1][l] < 220) {
                int x = 800 + l * 110;
                frame(x - rr, recY - rr, rr * 2, rr * 2, LANE_COL[l], 4);
            }
        }
        if (g.posMs < 0 && g.storyMode) {
            rect(190, 470, 900, 110, {10, 10, 24, 220});
            frame(190, 470, 900, 110, {255,255,255}, 3);
            textC(W/2, 495, g.cur.name, 7, {255,209,102});
            textC(W/2, 545, "GET READY...", 5, {255,255,255});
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
    IMG_Init(IMG_INIT_PNG); TTF_Init();

    Game g;
    g.songs = songList(); g.loadBest();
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
            bool navLeft = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_LEFT) ||
                           (e.type == SDL_CONTROLLERBUTTONDOWN &&
                            e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT);
            bool navRight = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_RIGHT) ||
                            (e.type == SDL_CONTROLLERBUTTONDOWN &&
                             e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
            bool storyBtn = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_s) ||
                            (e.type == SDL_CONTROLLERBUTTONDOWN &&
                             e.cbutton.button == SDL_CONTROLLER_BUTTON_Y);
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
                    static const int weekStart[7] = {0,3,5,8,11,13,16};
                    static const int weekLen[7] = {3,2,3,3,2,3,3};
                    bool offDown = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_MINUS) ||
                        (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
                    bool offUp = (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_EQUALS) ||
                        (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                    if (offDown) g.offsetMs -= 10;
                    else if (offUp) g.offsetMs += 10;
                    else if (storyBtn) { g.storyMode = !g.storyMode; playSfx("scrollMenu"); }
                    else if (navLeft) { g.diff = (g.diff + 2) % 3; playSfx("scrollMenu"); }
                    else if (navRight) { g.diff = (g.diff + 1) % 3; playSfx("scrollMenu"); }
                    else if (g.storyMode && navUp) g.weekSel = (g.weekSel + 6) % 7;
                    else if (g.storyMode && navDown) g.weekSel = (g.weekSel + 1) % 7;
                    else if (!g.storyMode && navUp) g.sel = (g.sel + (int)g.songs.size() - 1) % (int)g.songs.size();
                    else if (!g.storyMode && navDown) g.sel = (g.sel + 1) % (int)g.songs.size();
                    else if (confirm) {
                        playSfx("confirmMenu");
                        if (g.storyMode) { g.storyIdx = 0; g.sel = weekStart[g.weekSel]; }
                        g.startSong();
                    }
                    else if (back) { if (g.storyMode) g.storyMode = false; else g.state = State::Title; }
                } else if (g.state == State::Results && (confirm || back)) {
                    static const int weekStart[7] = {0,3,5,8,11,13,16};
                    static const int weekLen[7] = {3,2,3,3,2,3,3};
                    if (g.storyMode && confirm && g.health > 0 && g.storyIdx + 1 < weekLen[g.weekSel]) {
                        g.storyIdx++; g.sel = weekStart[g.weekSel] + g.storyIdx; g.startSong();
                    } else g.state = State::Menu;
                }
            }
        }
        double now = SDL_GetTicks(); g_nowMs = now;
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

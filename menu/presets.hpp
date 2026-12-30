// The looks to choose from under "Smoke Preset", and what happens to the player's own values meanwhile. Used by the menu plugin only: the smoke mod
// itself just reads the resulting values from the settings file.
#pragma once
#include "settings.hpp"
#include <string_view>

namespace smoke {
enum Look { REALISTIC, STRAUSS, OLD_23, OWN, LOOKS, MIXED = LOOKS };
inline constexpr const char* LOOK_NAMES[] = {"Realistic", "Strauss Zelnick", "OLD", "Own Settings", "Mixed"}; // Mixed: only shown under All Presets, when the parts differ
// What the tires throw up. Every part has its own preset, and choosing one never changes the others.
enum Part { TIRE_PART, DIRT_PART, SAND_PART, SNOW_PART, PARTS };
inline constexpr const char* PART_LABELS[] = {"Tire Smoke Preset", "Dirt Dust Preset", "Sand Dust Preset", "Snow Preset"};
inline constexpr const char* PART_KEYS[] = {"SmokePreset", "DirtPreset", "SandPreset", "SnowPreset"}; // in the settings file. The first one is what the only preset was called up to 4.1.11
inline constexpr const char* PART_HELP[] = {
    "The look of tire smoke, and of the air it moves in. Realistic: the defaults. Strauss Zelnick: big, soft, long smoke. OLD: the look of version 2.3. Own Settings: your own sliders. Change a slider of this part and it becomes Own Settings.",
    "The shape and thickness of dust from dirt, gravel and grass. OLD: thick, it moves almost like smoke. The color always comes from the ground. Does not change sand, snow or tire smoke.",
    "The shape and thickness of dust from sand. OLD: thick, it moves almost like smoke. The color always comes from the ground. Does not change dirt, snow or tire smoke.",
    "The look of the snow that tires throw up on snow and ice. Does not change dirt, sand or tire smoke."};
inline constexpr const char* LOOK_LABEL = "All Presets";
inline constexpr const char* LOOK_HELP = "Sets all four presets below at once. Shows Mixed when they differ. A preset fills in the sliders; your own values come back when you choose Own Settings. Presets leave performance settings alone. MAX Realism, while on, overrides parts of a preset.";

// Every setting has a row. KEEP: no preset touches it, because it is no matter of look or costs speed. A test fails when a setting has no row here.
//   Realistic         the defaults of the mod (a test compares them)
//   Strauss Zelnick   presets/Strauss Zelnick.ini. MAX Realism was on there and overrode Brightness (0.1 in the file) with 1.
//                     The table holds what was really seen, so the look is the same without MAX Realism.
//   OLD               presets/OLD (2.3).ini. It changes the look only: what 2.3 did not have yet stays on
struct LookRow { const char* key; float v[3]; };
inline constexpr float KEEP = -1e30f;
#define KEEP_ {KEEP, KEEP, KEEP}
inline constexpr LookRow LOOK_TABLE[] = {
    {"Enabled", KEEP_},
    {"TireLog", KEEP_},
    {"RemoveStockSmoke", KEEP_},
    //                        Realistic  Strauss  OLD
    {"OtherVehicles",           {6,      6,      6}},
    {"OtherVehiclesAmount",     {.6f,    1,      .6f}},
    {"OtherVehiclesDust", KEEP_},
    {"EmissionRate",            {1.5f,   1,      1.5f}},
    {"SmokeOpacity",            {.85f,   .5f,    1.25f}},
    {"SmokeBrightness",         {1,      1,      1}},
    {"SmokeColorTemperature",   {0,      0,      0}},
    {"SmokeLayering",           {0,      0,      2}},
    {"BrightestSmoke",          {.6f,    .6f,    .6f}},
    {"ShadowStrength",          {1,      1,      1.2f}},
    {"MaxRealism", KEEP_},
    {"Underglow",               {1,      1,      1}},
    {"UnderglowShadow",         {1,      1,      1}},
    {"SmokeHeight",             {1,      2,      1}},      // 2.3 had no limit; Medium comes closest beside the real 2.3 (High shoots up in a tower)
    {"DispersionScale",         {3,      3,      1}},
    {"ExpansionRate",           {.8f,    .15f,   0}},
    {"DispersionRate",          {.18f,   .03f,   0}},
    {"LowDensity",              {1,      1,      1}},
    {"LowBrightness",           {1,      1,      1}},
    {"LowEdges",                {1,      1,      1}},
    {"LowerTurbulence",         {.55f,   .55f,   .55f}},
    {"LowerHalfLife",           {4.2f,   4.2f,   4.2f}},
    {"HighDensity",             {1,      .7f,    1}},
    {"HighBrightness",          {1,      1,      1}},
    {"HighEdges",               {1,      .75f,   1}},
    {"UpperErosion",            {.06f,   .06f,   .06f}},
    {"UpperTurbulence",         {1.35f,  1.35f,  1.35f}},
    {"UpperHalfLife",           {1.6f,   1.6f,   1.6f}},
    {"UpperStart",              {.8f,    .8f,    .8f}},
    {"UpperTransition",         {1.6f,   1.6f,   1.6f}},
    {"SmokeConcrete",           {.9f,    .9f,    1}},      // 2.3: the same smoke on every ground, wet or dry
    {"SmokeStone",              {.7f,    .7f,    1}},
    {"SmokeMetal",              {.35f,   .35f,   1}},
    {"SmokeWood",               {.3f,    .3f,    1}},
    {"SmokeDirt", KEEP_},       // tire smoke on loose ground: white smoke there would hide the color of the dust, so no preset sets these six
    {"SmokeMud", KEEP_},
    {"SmokeSand", KEEP_},
    {"SmokeGravel", KEEP_},
    {"SmokeGrass", KEEP_},
    {"SmokeSnow", KEEP_},
    {"NoSmokeOnWet",            {1,      1,      0}},
    {"SmokeWetRoad",            {.25f,   .25f,   1}},
    {"DrivingDust", KEEP_},     // these four and OtherVehiclesDust work on every kind of ground alike, so no single preset may change them
    {"DustFromAllTires", KEEP_},
    {"RoadDust", KEEP_},
    {"DirtDustAmount",          {1,      1,      1}},
    {"DirtDustDensity",         {.4f,    .7f,    1}},
    {"DirtDustLinger",          {1,      2,      1}},
    {"SandDustAmount",          {1,      1,      1}},
    {"SandDustDensity",         {.45f,   .45f,   1}},
    {"SandDustLinger",          {1,      1,      1}},
    {"SandDustWeight",          {1,      1,      .4f}},
    {"SandColor", KEEP_},
    {"SnowSprayAmount",         {1,      1.5f,   1}},
    {"SnowSprayThickness",      {.9f,    .6f,    1.2f}},
    {"SnowSprayLinger",         {1,      2,      1.5f}},
    {"GravelDustAmount",        {1,      1,      1}},
    {"GravelDustDensity",       {.55f,   .55f,   1}},
    {"GravelDustLinger",        {1,      1,      1}},
    {"GrassDustAmount",         {1,      3,      1}},
    {"GrassDustDensity",        {.4f,    .4f,    1}},
    {"GrassDustLinger",         {1,      1,      1}},
    {"DustWeight",              {1,      1,      .4f}},
    {"GroundTint", KEEP_},      // the color comes from the ground itself: presets set only shape, amount and thickness
    {"ColorFromTracks", KEEP_},
    {"SoilUnderGrass", KEEP_},
    {"SmokeQuality", KEEP_},    // speed
    {"QualityDropOff", KEEP_},  // speed
    {"TrailLinger",             {1,      1,      .3f}},    // 2.3 smoke did not linger; .3 covers as much of the picture after 20 s as the real 2.3
    {"MaximumLifetime",         {600,    600,    600}},
    {"HotTrackSmoke",           {1,      1,      1}},
    {"HotTrackSeconds",         {8,      8,      8}},
    {"SessionHaze",             {1,      3.5f,   1}},
    {"SessionHazeMinutes",      {5,      5,      5}},
    {"TireHeat",                {1,      0,      1}},
    {"WarmUpSeconds",           {1.8f,   1.8f,   1.8f}},
    {"SimulationSpeed",         {1,      1,      1}},
    {"Gravity",                 {1,      1.5f,   1}},
    {"Buoyancy",                {1.1f,   1.1f,   1.1f}},
    {"TireRoll",                {1,      1,      1}},
    {"GroundRoll",              {1,      1,      1}},
    {"BurnoutJet",              {6.5f,   10,     6.5f}},
    {"CarWake",                 {1,      3,      1}},
    {"WeatherWind",             {1,      1,      1}},
    {"WindX", KEEP_},           // set by hand
    {"WindY", KEEP_},
    {"PerformancePreset", KEEP_},
    {"Resolution", KEEP_},
    {"RenderDistance", KEEP_},
    {"CloseUpDetail", KEEP_},   // speed
    {"MeasuredCarShape",        {1,      1,      1}},
    {"FindWallsAndCeilings", KEEP_}, // the way out if the search has a fault: only the player switches it
    {"SmokeHitsWalls",          {1,      1,      1}},
    {"FineRaySteps", KEEP_},
    {"FarStepScale", KEEP_},
    {"LightRayLength", KEEP_},
    {"LightRayDetail", KEEP_},
    {"MovingEmission",          {1.25f,  1.25f,  1.25f}},
    {"FadeInSeconds",           {.55f,   .55f,   .55f}},
    {"WarmUpCurve",             {1.25f,  1.25f,  1.25f}},
    {"MaturationSeconds",       {.6f,    .6f,    .6f}},
    {"YoungSmoke",              {.05f,   .05f,   .05f}},
    {"SourcePulse",             {.18f,   .18f,   .18f}},
    {"SourceWidth",             {.85f,   .85f,   .85f}},
    {"SourceLength",            {.85f,   .85f,   .85f}},
    {"WheelSwirl",              {1.4f,   1.4f,   1.4f}},
    {"WheelRadius",             {.38f,   .38f,   .38f}},
    {"WheelSwirlWidth",         {.3f,    .3f,    .3f}},
    {"WheelWake",               {1,      1,      1}},
    {"BodyProtection",          {1,      1,      1}},
    {"TrafficStrength",         {1,      1,      1}},
    {"TurbulenceScale",         {1,      1,      1}},
    {"MotionSpeed",             {1,      1,      1}},
    {"Vorticity",               {1,      1,      1}},
    {"AirDrag",                 {1,      1,      1}},
    {"HeatLifetime",            {2,      2,      2}},
    {"HeightTrim",              {1,      1,      1}},
    {"UpperLift",               {.4f,    .4f,    .4f}},
    {"PressureSteps", KEEP_},   // speed
    {"BillowContrast",          {1,      1,      1}},
    {"DetailScale",             {1.05f,  1.05f,  1.05f}},
    {"DetailStrength",          {1,      1,      1}},
    {"SurfaceSoftness",         {.16f,   .16f,   .16f}},
    {"WorldLight",              {1,      1,      1}},
    {"Reflections",             {1,      1,      1}},
    {"TintRed",                 {1,      1,      1}},
    {"TintGreen",               {1,      1,      1}},
    {"TintBlue",                {1,      1,      1}},
    {"OldSmokeQuality", KEEP_}, // speed
    {"GpuBudget", KEEP_},
    {"SleepSeconds", KEEP_},    // when the simulation stops
    {"AfterDLSS", KEEP_},       // how it is connected
    {"SmoothGradients",         {1,      1,      1}},
    {"Debug", KEEP_},
    {"SunAndMoon", KEEP_},
    {"SunAndMoonStrength", KEEP_},
    {"SunShaftFade", KEEP_},
    {"GameLamps", KEEP_},
    {"ShowCeilings", KEEP_},
};
#undef KEEP_

using Values = std::array<float, SETTING_COUNT>;
inline float fit(const Setting& s, float v) { return s.flag ? (v > .5f ? 1.f : 0.f) : std::clamp(s.names ? std::round(v) : v, s.lo, s.hi); }
inline Values from(Conf c) { Values v; for (size_t i = 0; i < SETTING_COUNT; i++) v[i] = get_value(SETTINGS[i], c); return v; }
inline bool alike(float a, float b) { return std::abs(a - b) <= 1e-5f * std::max(1.f, std::max(std::abs(a), std::abs(b))); } // the file holds six digits
inline const LookRow* look_row(size_t i)
{
    static const auto at = [] { std::array<const LookRow*, SETTING_COUNT> a{}; for (size_t k = 0; k < SETTING_COUNT; k++) for (auto& r : LOOK_TABLE) if (!strcmp(r.key, SETTINGS[k].key)) a[k] = &r; return a; }();
    return at[i];
}
inline bool is_look(size_t i) { const auto* r = look_row(i); return r && r->v[0] != KEEP; } // does a preset set it?
inline Part part_of(size_t i)
{
    const std::string_view k = SETTINGS[i].key;
    if (k.starts_with("Snow")) return SNOW_PART;
    if (k.starts_with("Sand")) return SAND_PART;
    for (auto p : {"Dirt", "Gravel", "Grass", "DustWeight", "GroundTint", "SoilUnderGrass"}) if (k.starts_with(p)) return DIRT_PART;
    return TIRE_PART;
}
inline bool in_part(size_t i, int p) { return is_look(i) && part_of(i) == p; }

// The sliders as they stand, which look each part has, and the player's own values while a preset has replaced them.
struct Looks {
    Values now = from({}), own{}, earlier{};
    std::array<int, PARTS> look{};                          // REALISTIC
    std::array<bool, PARTS> has_own{}, has_earlier{};       // earlier: own values that a changed slider or Restore Defaults replaced

    static void take(Values& to, const Values& v, int p) { for (size_t i = 0; i < SETTING_COUNT; i++) if (in_part(i, p)) to[i] = v[i]; }
    static bool same(const Values& a, const Values& b, int p) { for (size_t i = 0; i < SETTING_COUNT; i++) if (in_part(i, p) && !alike(a[i], b[i])) return false; return true; }
    static bool same(const Values& a, const Values& b) { for (int p = 0; p < PARTS; p++) if (!same(a, b, p)) return false; return true; }
    static Values with(Values v, int k, int p) { for (size_t i = 0; i < SETTING_COUNT; i++) if (in_part(i, p)) v[i] = fit(SETTINGS[i], look_row(i)->v[k]); return v; }
    static Values with(Values v, int k) { for (int p = 0; p < PARTS; p++) v = with(v, k, p); return v; }
    bool is(int k, int p) const { return same(now, with(now, k, p), p); }
    int matching(int p) const { for (int k = 0; k < OWN; k++) if (is(k, p)) return k; return OWN; }
    int all() const { for (int k : look) if (k != look[0]) return MIXED; return look[0]; }

    void choose(int k, int p)
    {
        if (k < 0 || k >= LOOKS || k == look[p]) return;
        if (look[p] == OWN || !has_own[p]) { take(own, now, p); has_own[p] = true; } // also what was there before the very first preset
        if (k != OWN) now = with(now, k, p);
        else { take(now, own, p); has_own[p] = false; }
        look[p] = k;
    }
    void choose(int k) { for (int p = 0; p < PARTS; p++) choose(k, p); } // all parts at once. MIXED is no choice and changes nothing
    // A slider was moved. True when that turned a preset into Own Settings.
    bool change(size_t i, float v)
    {
        v = fit(SETTINGS[i], v);
        if (alike(now[i], v)) return false;
        now[i] = v;
        if (!is_look(i) || look[part_of(i)] == OWN) return false;
        become_own(part_of(i));
        return true;
    }
    void restore(unsigned pages)
    {
        const Values before = now, d = from({});
        for (size_t i = 0; i < SETTING_COUNT; i++) if (pages >> SETTINGS[i].page & 1) now[i] = d[i];
        for (int p = 0; p < PARTS; p++) {
            const bool changed = !same(before, now, p);
            if (is(REALISTIC, p)) {
                if (look[p] == OWN && changed) { take(own, before, p); has_own[p] = true; }
                look[p] = REALISTIC;
            } else if (look[p] != OWN) { if (!is(look[p], p)) become_own(p); }
            else if (changed) { take(earlier, before, p); has_earlier[p] = true; }
        }
    }
    // Swaps the own values with those they replaced. A part in a preset is left alone: its own values wait under Own Settings.
    bool bring_back()
    {
        bool any = false;
        for (int p = 0; p < PARTS; p++) if (has_earlier[p] && (look[p] == OWN || !has_own[p])) {
            const Values was = now;
            take(now, earlier, p); take(earlier, was, p); look[p] = OWN; any = true;
        }
        return any;
    }
    // Lines for the settings file, after the settings themselves.
    void write(std::ostream& f) const
    {
        f << "\n; --- Presets. Choose them in the menu. 1 Realistic, 2 Strauss Zelnick, 3 OLD, 4 Own Settings\n";
        for (int p = 0; p < PARTS; p++) f << PART_KEYS[p] << " = " << look[p] + 1 << " ; " << PART_LABELS[p] << "\n";
        const auto set = [&](const char* name, const char* note, const Values& v, auto&& wanted) { bool said = false; for (size_t i = 0; i < SETTING_COUNT; i++) if (is_look(i) && wanted(part_of(i))) { if (!said) f << note; said = true; char b[96]; snprintf(b, sizeof b, "%s.%s = %.6g\n", name, SETTINGS[i].key, v[i]); f << b; } };
        set("Own", "; Your own values. They come back when you choose Own Settings.\n", own, [&](int p) { return look[p] != OWN && has_own[p]; });
        set("Earlier", "; Own values from before. Bring Back Earlier Own Settings swaps them in.\n", earlier, [&](int p) { return bool(has_earlier[p]); });
    }
    // text: the whole settings file. The values always stay as they are; a part gets a preset's name only if its values are the same.
    // Up to 4.1.11 there was one preset for everything, before 4.1.4 none.
    static Looks read(const std::string& text, bool* before_3 = nullptr)
    {
        Looks l; std::istringstream a(text); l.now = from(parse_ini(a, before_3)); l.own = l.earlier = l.now;
        std::istringstream in(text); int told[PARTS]{}; std::array<bool, SETTING_COUNT> seen[2]{};
        for (std::string line; std::getline(in, line);) {
            if (auto c = line.find_first_of(";#"); c != line.npos) line.resize(c);
            const auto eq = line.find('='); if (eq == line.npos) continue;
            std::string key = line.substr(0, eq); std::erase_if(key, [](unsigned char x) { return std::isspace(x); });
            const std::string value = line.substr(eq + 1); char* end; const float v = std::strtof(value.c_str(), &end); if (end == value.c_str() || !std::isfinite(v)) continue;
            for (int p = 0; p < PARTS; p++) if (key == PART_KEYS[p]) told[p] = int(std::clamp(v, 0.f, 99.f));
            for (int k = 0; k < 2; k++) if (const std::string_view p = k ? "Earlier." : "Own."; key.starts_with(p))
                for (size_t i = 0; i < SETTING_COUNT; i++) if (is_look(i) && key.compare(p.size(), key.npos, SETTINGS[i].key) == 0) { (k ? l.earlier : l.own)[i] = fit(SETTINGS[i], v); seen[k][i] = true; (k ? l.has_earlier : l.has_own)[part_of(i)] = true; }
        }
        for (size_t i = 0; i < SETTING_COUNT; i++) if (const char* from_ = came_from(SETTINGS[i].key))
            for (size_t j = 0; j < SETTING_COUNT; j++) if (!strcmp(SETTINGS[j].key, from_)) for (int k = 0; k < 2; k++) if (!seen[k][i] && seen[k][j]) (k ? l.earlier : l.own)[i] = (k ? l.earlier : l.own)[j];
        const bool one = !told[DIRT_PART] && !told[SAND_PART] && !told[SNOW_PART];
        // The OLD of up to 4.1.11 switched off what now belongs to every ground. That part of it goes back to the player's own; its other values stay, so nothing looks different until a preset is chosen.
        if (one && told[0] - 1 == OLD_23) for (const char* k : {"DrivingDust", "DustFromAllTires", "RoadDust", "ColorFromTracks", "OtherVehiclesDust"}) for (size_t i = 0; i < SETTING_COUNT; i++) if (!strcmp(SETTINGS[i].key, k)) { const auto at = text.find(std::string("\nOwn.") + k + " = "); l.now[i] = at == text.npos ? from({})[i] : fit(SETTINGS[i], std::strtof(text.c_str() + at + strlen(k) + 8, nullptr)); }
        // Up to 4.1.13 presets also set the color of dust and the tire smoke on loose ground. OLD took nearly all color out of it: that goes back to the player's own.
        for (const char* k : {"SmokeDirt", "SmokeMud", "SmokeSand", "SmokeGravel", "SmokeGrass", "SmokeSnow", "GroundTint", "SandColor", "SoilUnderGrass"}) for (size_t i = 0; i < SETTING_COUNT; i++) if (!strcmp(SETTINGS[i].key, k))
            if (const auto at = text.find(std::string("\nOwn.") + k + " = "); at != text.npos && (one ? told[0] : told[part_of(i)]) - 1 == OLD_23) l.now[i] = fit(SETTINGS[i], std::strtof(text.c_str() + at + strlen(k) + 8, nullptr));
        for (int p = 0; p < PARTS; p++) {
            const int t = (one ? told[0] : told[p]) - 1;
            if (t < 0 || t >= LOOKS) l.look[p] = p && l.look[0] < OWN && l.is(l.look[0], p) ? l.look[0] : l.matching(p); // two presets can be the same for one part: then the one of the tire smoke
            else if (t == OWN) l.look[p] = OWN;
            else if (l.look[p] = t; !l.is(t, p)) { if (one && p == SNOW_PART) l.look[p] = l.matching(p); /* the file knows no snow yet */ else l.become_own(p); } // edited by hand, or a preset that has changed since
            if (l.look[p] == OWN) l.has_own[p] = false;
        }
        return l;
    }
private:
    void become_own(int p) { if (has_own[p] && !same(own, now, p)) { take(earlier, own, p); has_earlier[p] = true; } has_own[p] = false; look[p] = OWN; }
};

// The whole settings file.
inline constexpr const char* MARK = "; Fluid Smoke Dynamics settings, written by the settings panel.";
inline void write_settings(std::ostream& f, const Looks& l)
{
    const Values& v = l.now;
    f << MARK << "\n; You can also edit and save this file while playing. Your own comments are lost when the menu writes it.\n";
    const char* group = "";
    for (size_t i = 0; i < SETTING_COUNT; i++) {
        const Setting& s = SETTINGS[i];
        const char* key = s.old_key ? s.old_key : s.key; // the old names, so version 2.3 can read the file too
        if (strcmp(group, s.group)) f << "\n; --- " << (s.page == SIMPLE ? "Simple" : "Advanced") << ": " << (group = s.group) << "\n";
        char line[480];
        if (s.flag) snprintf(line, sizeof line, "%s = %d ; %s. %s\n", key, int(v[i]), s.label, s.help);
        else snprintf(line, sizeof line, "%s = %.6g ; %s, %g to %g. %s\n", key, v[i], s.label, s.lo, s.hi, s.help);
        f << line;
    }
    l.write(f);
}
}

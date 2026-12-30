// Every setting of the mod, in one table. The renderer and the ViSE menu plugin both use it.
#pragma once
#include "params.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace smoke {

struct Conf {
    bool active = true, vanilla = true, after_dlss = false;
    Tuning r;
    Options o;
    float iter = 24;
};

enum Page { SIMPLE, ADVANCED, PAGES };

struct Setting {
    Page page;
    const char *group, *key, *old_key; // old_key: French name used up to 2.3. Written to the file, so 2.3 can still read it
    const char *label, *help;
    float lo, hi, step;
    float& (*num)(Conf&);  // a slider ...
    bool& (*flag)(Conf&);  // ... or an on/off switch
    const char* const* names = nullptr; // a slider with named steps from 0: shown as a list
};

#define NUM(x) [](Conf& c) -> float& { return c.x; }, nullptr
#define FLAG(x) 0, 1, 1, nullptr, [](Conf& c) -> bool& { return c.x; }

inline constexpr const char* HEIGHTS[] = {"Low", "Medium", "High", "Uncapped"};
inline constexpr const char* PRESETS[] = {"Own Settings", "High", "Medium", "Low", "Very Low"};
inline constexpr const char* LAYERING[] = {"Natural", "Veil", "Classic"};
inline const Setting SETTINGS[] = {
    // ------------------------------------------------------------ Simple: the big, visible changes
    {SIMPLE, "General", "Enabled", "Actif", "Fluid Smoke Dynamics", "Turns the whole mod on or off.", FLAG(active)},
    {SIMPLE, "General", "RemoveStockSmoke", "EnleverFumeeOrigine", "Hide Stock Tire Smoke", "Hides the game's own tire smoke while the new smoke is working.", FLAG(vanilla)},
    {SIMPLE, "General", "OtherVehicles", nullptr, "Other Vehicles That Smoke", "How many other vehicles around you can make tire smoke and dust at the same time, nearest first, up to about 65 m away. 0 is only your own.", 0, 16, 1, NUM(o.otherCars)},
    {SIMPLE, "General", "OtherVehiclesAmount", nullptr, "Other Vehicles' Smoke Amount", "How much tire smoke other vehicles make, compared with yours. 1 is the same.", 0, 2, .05f, NUM(o.othersAmount)},
    {SIMPLE, "General", "OtherVehiclesDust", nullptr, "Other Vehicles' Dust Amount", "How much dust and snow other vehicles kick up on loose ground, compared with yours. 1 is the same, 0 is none.", 0, 2, .05f, NUM(o.othersDust)},
    {SIMPLE, "Look", "EmissionRate", nullptr, "Asphalt Smoke Amount", "How much smoke the tires make on asphalt. The other kinds of ground are set below, compared with this.", 0, 4, .05f, NUM(r.EmissionRate)},
    {SIMPLE, "Look", "SmokeOpacity", nullptr, "Opacity", "How thick and solid all smoke looks. Low Smoke and High Smoke below have their own density on top of this.", .1f, 4, .05f, NUM(r.SmokeOpacity)},
    {SIMPLE, "Look", "SmokeBrightness", nullptr, "Brightness", "How bright the smoke is.", .1f, 4, .05f, NUM(r.SmokeBrightness)},
    {SIMPLE, "Look", "SmokeColorTemperature", nullptr, "Smoke Color Temperature", "-1 is cool, 1 is warm. At 0 smoke is neutral and takes its color only from the light of the game. Changes the color, not the brightness, and leaves dust alone.", -1, 1, .05f, NUM(o.warmth)},
    {SIMPLE, "Look", "SmokeLayering", nullptr, "Smoke Layering", "How layers of smoke add up. 0 is Natural: deeper layers get less light, so thick smoke stays gray-white. 1 is Veil: like Natural, but never fully solid. 2 is Classic: as in 3.7, brighter.", 0, 2, 1, NUM(o.layering), LAYERING},
    {SIMPLE, "Look", "BrightestSmoke", nullptr, "Brightest Smoke", "The brightest that smoke can get, compared with white paper in the same light. Real tire smoke is about 0.6. Not used by Classic.", .2f, 1, .05f, NUM(o.whitest)},
    {SIMPLE, "Look", "ShadowStrength", nullptr, "Shadows", "All shadows the smoke makes: on itself, and on the road, walls and cars, from the sky and lamps. 1 is realistic, 0 is none.", 0, 3, .05f, NUM(r.ShadowStrength)},
    {SIMPLE, "Realism", "MaxRealism", nullptr, "MAX Realism", "EXPENSIVE. Sets the lighting to its true strength, with the highest quality the GPU Budget allows. Your own settings are kept for when you switch it off.", FLAG(o.maxReal)},
    {SIMPLE, "Realism", "SunAndMoon", nullptr, "Sun and Moon From The Game", "The real sun or moon lights the smoke. Direction, color, strength and shade come from the game itself, so smoke is bright in the sun and dark behind houses, trees and cars. If the game does not give this light, the smoke gets none.", FLAG(o.realSun)},
    {SIMPLE, "Realism", "SunAndMoonStrength", nullptr, "Sun and Moon Strength", "How strongly the sun or moon lights the smoke. 1 is as strong as in the game.", 0, 2, .05f, NUM(o.sunStrength)},
    {SIMPLE, "Realism", "SunShaftFade", nullptr, "Sun Shaft Fade", "Seconds until a sun shaft or a shade in the smoke has faded in or out. Higher is calmer, but the shade of a fast car trails behind it. 0 is instant.", 0, 3, .05f, NUM(o.sunFade)},
    {SIMPLE, "Realism", "GameLamps", nullptr, "Lamps From The Game", "EXPERIMENTAL: can flicker. At night, headlights, street lamps and other lamps light the smoke. Place, direction, color, strength and reach come from the game itself. Their light fades on its way through the smoke and is blocked by cars, people, walls and ceilings.", FLAG(o.gameLamps)},
    {SIMPLE, "Realism", "Underglow", nullptr, "Underglow in Smoke", "Lights smoke with the glow under your car and the nearest other car. Color and strength are measured from the glow on the road; the car's body and wheels cast shadows. 1 is realistic, 0 is none.", 0, 3, .05f, NUM(o.underglow)},
    {SIMPLE, "Realism", "UnderglowShadow", nullptr, "Underglow Shadow", "How dark the shadow is that your car throws into its own glowing smoke. 1 is realistic, 2 is stronger, 0 is no car shadow. The glow beside the car stays the same.", 0, 2, .05f, NUM(o.glowShadow)},
    {SIMPLE, "Shape", "SmokeHeight", nullptr, "Smoke Height", "0 is Low: a foot at most. 1 is Medium: about the roof of the car. 2 is High: well above the car. 3 is Uncapped: old smoke keeps rising, up to 40 m, and goes where the game's wind takes it.", 0, 3, 1, NUM(o.level), HEIGHTS},
    {SIMPLE, "Shape", "DispersionScale", nullptr, "Dispersion", "How far the smoke spreads out. Scales the two rates below and the sideways swirling.", 0, 3, .05f, NUM(o.dispersion)},
    {SIMPLE, "Shape", "ExpansionRate", nullptr, "Expansion Rate", "EXPERIMENTAL: hardly changes the smoke. How fast fresh hot smoke swells up as it leaves the tire.", 0, 3, .05f, NUM(o.expansion)},
    {SIMPLE, "Shape", "DispersionRate", nullptr, "Dispersion Rate", "How fast smoke thins out into the air around it.", 0, 1, .01f, NUM(o.spread)},
    {SIMPLE, "Low Smoke", "LowDensity", nullptr, "Low Smoke Density", "How thick the smoke near the road is. Smoke between low and high is a mix of both.", 0, 4, .05f, NUM(o.low.density)},
    {SIMPLE, "Low Smoke", "LowBrightness", nullptr, "Low Smoke Brightness", "How bright the smoke near the road is.", .1f, 3, .05f, NUM(o.low.brightness)},
    {SIMPLE, "Low Smoke", "LowEdges", nullptr, "Low Smoke Edges", "Higher gives the smoke near the road sharper billows, lower makes it a softer haze.", .25f, 3, .05f, NUM(o.low.edges)},
    {SIMPLE, "Low Smoke", "LowerTurbulence", nullptr, "Low Smoke Turbulence", "Random swirling close to the ground.", 0, 3, .05f, NUM(r.LowerTurbulence)},
    {SIMPLE, "Low Smoke", "LowerHalfLife", nullptr, "Low Smoke Lifetime", "Seconds for smoke near the ground to fade by half.", .3f, 20, .1f, NUM(r.LowerHalfLife)},
    {SIMPLE, "High Smoke", "HighDensity", nullptr, "High Smoke Density", "How thick risen smoke is.", 0, 4, .05f, NUM(o.high.density)},
    {SIMPLE, "High Smoke", "HighBrightness", nullptr, "High Smoke Brightness", "How bright risen smoke is.", .1f, 3, .05f, NUM(o.high.brightness)},
    {SIMPLE, "High Smoke", "HighEdges", nullptr, "High Smoke Edges", "Higher gives risen smoke sharper billows, lower makes it a softer haze.", .25f, 3, .05f, NUM(o.high.edges)},
    {SIMPLE, "High Smoke", "UpperErosion", nullptr, "High Smoke Break-Up", "How much risen smoke breaks into wisps.", 0, .4f, .01f, NUM(r.UpperErosion)},
    {SIMPLE, "High Smoke", "UpperTurbulence", nullptr, "High Smoke Turbulence", "Random swirling in risen smoke.", 0, 4, .05f, NUM(r.UpperTurbulence)},
    {SIMPLE, "High Smoke", "UpperHalfLife", nullptr, "High Smoke Lifetime", "Seconds for risen smoke to fade by half. Lower makes a smaller cloud.", .3f, 20, .1f, NUM(r.UpperHalfLife)},
    {SIMPLE, "High Smoke", "UpperStart", nullptr, "High Smoke Start", "Height in meters where low smoke begins to turn into high smoke. Doubled at the heights High and Uncapped.", 0, 3, .05f, NUM(r.UpperStart)},
    {SIMPLE, "High Smoke", "UpperTransition", nullptr, "High Smoke Blend", "Meters over which low smoke turns into high smoke. Doubled at the heights High and Uncapped.", .5f, 4, .05f, NUM(r.UpperTransition)},
    {SIMPLE, "Ground", "SmokeConcrete", nullptr, "Smoke on Concrete", "Tire smoke on concrete roads and paving, compared with asphalt. 1 is the same.", 0, 2, .05f, NUM(o.ground[CONCRETE])},
    {SIMPLE, "Ground", "SmokeStone", nullptr, "Smoke on Brick and Stone", "Tire smoke on brick, cobbles and stone, compared with asphalt.", 0, 2, .05f, NUM(o.ground[STONE])},
    {SIMPLE, "Ground", "SmokeMetal", nullptr, "Smoke on Metal", "Tire smoke on metal, like bridge gratings and ramps, compared with asphalt.", 0, 2, .05f, NUM(o.ground[METAL])},
    {SIMPLE, "Ground", "SmokeWood", nullptr, "Smoke on Wood and Indoors", "Tire smoke on wood, piers and indoor floors, compared with asphalt.", 0, 2, .05f, NUM(o.ground[WOOD])},
    {SIMPLE, "Ground", "SmokeDirt", nullptr, "Smoke on Dirt", "Tire smoke on dirt and soil, compared with asphalt. Dust From Driving is separate.", 0, 2, .05f, NUM(o.ground[DIRT])},
    {SIMPLE, "Ground", "SmokeMud", nullptr, "Smoke on Mud", "Tire smoke on mud and swamp, and on dirt, sand, gravel and grass soaked by rain. Realistic is 0.", 0, 2, .05f, NUM(o.ground[MUD])},
    {SIMPLE, "Ground", "SmokeSand", nullptr, "Smoke on Sand", "Tire smoke on sand, compared with asphalt. Realistic is 0.", 0, 2, .05f, NUM(o.ground[SAND])},
    {SIMPLE, "Ground", "SmokeGravel", nullptr, "Smoke on Gravel", "Tire smoke on gravel, compared with asphalt. Realistic is 0.", 0, 2, .05f, NUM(o.ground[GRAVEL])},
    {SIMPLE, "Ground", "SmokeGrass", nullptr, "Smoke on Grass", "Tire smoke on grass and leaves, compared with asphalt. Realistic is 0.", 0, 2, .05f, NUM(o.ground[GRASS])},
    {SIMPLE, "Ground", "SmokeSnow", nullptr, "Smoke on Snow and Ice", "Tire smoke on snow and ice, and on any road covered by snowy weather. Realistic is 0.", 0, 2, .05f, NUM(o.ground[SNOW])},
    {SIMPLE, "Ground", "NoSmokeOnWet", nullptr, "No Smoke on Wet Ground", "On: wet ground and wet tires never smoke, whatever the other sliders say. Under a bridge or roof the road is dry: spin the tires until they are dry too, then they smoke.", FLAG(o.noWet)},
    {SIMPLE, "Ground", "SmokeWetRoad", nullptr, "Smoke on Wet Roads", "How much of the smoke is left on a soaked road. Follows the rain and puddles in the game.", 0, 1, .05f, NUM(o.wetRoad)},
    {SIMPLE, "Dust", "DrivingDust", nullptr, "Dust From Driving", "Dust kicked up by just driving on dry dirt, sand, gravel and grass, no drift needed. Grows with speed. 0 is off.", 0, 3, .05f, NUM(o.driveDust)},
    {SIMPLE, "Dust", "DustFromAllTires", nullptr, "Dust From All Tires", "On: every rolling tire kicks up the same dust. Off: mostly the rear ones.", FLAG(o.allTiresDust)},
    {SIMPLE, "Dust", "RoadDust", nullptr, "Dust From Paved Roads", "Faint dust kicked up by driving on dry asphalt, concrete and other hard ground, compared with loose dirt. 0 is none.", 0, 1, .05f, NUM(o.roadDust)},
    {SIMPLE, "Dust", "DirtDustAmount", nullptr, "Dirt Dust Amount", "How much dust tires kick up from dirt and soil. 1 is realistic, 0 is none.", 0, 4, .05f, NUM(o.dust[DIRT].amount)},
    {SIMPLE, "Dust", "DirtDustDensity", nullptr, "Dirt Dust Density", "How thick dust from dirt and soil looks. 1 is as solid as tire smoke, lower is airier.", 0, 2, .05f, NUM(o.dust[DIRT].density)},
    {SIMPLE, "Dust", "DirtDustLinger", nullptr, "Dirt Dust Linger", "How long dust from dirt and soil hangs in the air. It is light, so the wind carries it far. 1 is realistic, 2 is twice as long.", .2f, 5, .1f, NUM(o.dust[DIRT].linger)},
    {SIMPLE, "Dust", "SandDustAmount", nullptr, "Sand Dust Amount", "How much dust tires kick up from sand. 1 is realistic, 0 is none.", 0, 4, .05f, NUM(o.dust[SAND].amount)},
    {SIMPLE, "Dust", "SandDustDensity", nullptr, "Sand Dust Density", "How thick dust from sand looks. 1 is as solid as tire smoke, lower is airier.", 0, 2, .05f, NUM(o.dust[SAND].density)},
    {SIMPLE, "Dust", "SandDustLinger", nullptr, "Sand Dust Linger", "How long dust from sand hangs in the air. Most of it settles in a few seconds. 1 is realistic, 2 is twice as long.", .2f, 5, .1f, NUM(o.dust[SAND].linger)},
    {SIMPLE, "Dust", "SandDustWeight", nullptr, "Sand Dust Weight", "How firmly sand settles back down. 1 is realistic, higher falls faster, 0 makes it move like smoke.", 0, 3, .05f, NUM(o.sandWeight)},
    {SIMPLE, "Dust", "SandColor", nullptr, "Sand Color in Dust", "Colors sand dust with the real color of the sand under the tires. 0 keeps it white, 1 is the true share of dust, 10 is ten times as strong.", 0, 10, .25f, NUM(o.sandTint)},
    {SIMPLE, "Dust", "GravelDustAmount", nullptr, "Gravel Dust Amount", "How much dust tires kick up from gravel. 1 is realistic, 0 is none.", 0, 4, .05f, NUM(o.dust[GRAVEL].amount)},
    {SIMPLE, "Dust", "GravelDustDensity", nullptr, "Gravel Dust Density", "How thick dust from gravel looks. 1 is as solid as tire smoke, lower is airier.", 0, 2, .05f, NUM(o.dust[GRAVEL].density)},
    {SIMPLE, "Dust", "GravelDustLinger", nullptr, "Gravel Dust Linger", "How long dust from gravel hangs in the air. It is heavy and drops fast. 1 is realistic, 2 is twice as long.", .2f, 5, .1f, NUM(o.dust[GRAVEL].linger)},
    {SIMPLE, "Dust", "GrassDustAmount", nullptr, "Grass Dust Amount", "How much dust tires kick up from grass and leaves. 1 is realistic, 0 is none.", 0, 4, .05f, NUM(o.dust[GRASS].amount)},
    {SIMPLE, "Dust", "GrassDustDensity", nullptr, "Grass Dust Density", "How thick dust from grass and leaves looks. 1 is as solid as tire smoke, lower is airier.", 0, 2, .05f, NUM(o.dust[GRASS].density)},
    {SIMPLE, "Dust", "GrassDustLinger", nullptr, "Grass Dust Linger", "How long dust from grass hangs in the air. 1 is realistic, 2 is twice as long.", .2f, 5, .1f, NUM(o.dust[GRASS].linger)},
    {SIMPLE, "Dust", "DustWeight", nullptr, "Dust Weight", "How much the kind of ground decides how its dust moves. Dirt floats and hangs in the air, gravel is heavy and drops fast. 1 is realistic, 0 makes it move like smoke. Sand and snow have their own.", 0, 3, .05f, NUM(o.dustWeight)},
    {SIMPLE, "Dust", "GroundTint", nullptr, "Ground Color in Smoke", "Colors the dust from dirt, gravel and grass with the real color of that ground, as it is on screen. Sand has its own. Tire smoke from hard roads keeps its own color. 0 keeps it white, 1 is the true share of dust, 10 is ten times as strong.", 0, 10, .25f, NUM(o.groundTint)},
    {SIMPLE, "Dust", "ColorFromTracks", nullptr, "Color From Tire Tracks", "On: the color of dust is measured in the track right behind each tire. Off: a fixed color for each kind of ground.", FLAG(o.trackColor)},
    {SIMPLE, "Dust", "SoilUnderGrass", nullptr, "Brown Dirt Under Grass", "On: tires on grass throw up the brown soil under it. Off: the color of the grass itself.", FLAG(o.soilUnderGrass)},
    {SIMPLE, "Snow", "SnowSprayAmount", nullptr, "Snow Spray Amount", "How much snow the tires throw up on snow and ice, and nowhere else. 1 is realistic, 0 is none.", 0, 4, .05f, NUM(o.dust[SNOW].amount)},
    {SIMPLE, "Snow", "SnowSprayThickness", nullptr, "Snow Spray Thickness", "How thick the snow spray looks. 1 is as solid as tire smoke, lower is airier.", 0, 2, .05f, NUM(o.dust[SNOW].density)},
    {SIMPLE, "Snow", "SnowSprayLinger", nullptr, "Snow Spray Linger", "How long the snow spray stays in the air. It is heavy and falls back down in a few seconds. 1 is realistic, 2 is twice as long.", .2f, 5, .1f, NUM(o.dust[SNOW].linger)},
    {SIMPLE, "Quality", "SmokeQuality", nullptr, "Smoke Quality", "EXPENSIVE at high values. Quality of fresh smoke: ray steps and fine detail. Higher costs more GPU time.", .25f, 2, .05f, NUM(o.quality)},
    {SIMPLE, "Quality", "QualityDropOff", nullptr, "Quality Drop-Off", "Seconds until smoke has dropped to the quality of old smoke.", .5f, 20, .5f, NUM(o.dropoff)},
    {SIMPLE, "Duration", "TrailLinger", nullptr, "Trail Linger", "How long smoke and the trail behind the car hang around. 1 is realistic, 3 lasts three times as long.", .2f, 5, .1f, NUM(o.linger)},
    {SIMPLE, "Duration", "MaximumLifetime", nullptr, "Maximum Lifetime", "The most seconds any smoke, dust or haze can stay in the air. It thins out sooner to be gone by then. At 600, haze in closed air follows Session Haze Time alone.", 5, 600, 5, NUM(o.maxLife)},
    {SIMPLE, "Duration", "HotTrackSmoke", nullptr, "Hot Track Smoke", "Low, dense smoke that keeps coming off the hot rubber your tires left on the road. 1 is realistic, 0 is none.", 0, 5, .1f, NUM(o.hotTrack)},
    {SIMPLE, "Duration", "HotTrackSeconds", nullptr, "Hot Track Time", "Seconds until the tire tracks have cooled and stop smoking. Rain cools them sooner.", 1, 60, 1, NUM(o.hotSeconds)},
    {SIMPLE, "Duration", "SessionHaze", nullptr, "Session Haze", "Light fog that smoke leaves behind in closed air, inside a building. Outside there is none: smoke thins out and is gone. 0 is none.", 0, 4, .1f, NUM(o.haze)},
    {SIMPLE, "Duration", "SessionHazeMinutes", nullptr, "Session Haze Time", "Minutes until half of the haze in closed air has settled.", .5f, 20, .5f, NUM(o.hazeMinutes)},
    {SIMPLE, "Tires", "TireHeat", nullptr, "Tire Heat", "On: a tire has to get hot before it smokes. Harder skids heat it faster, rolling cools it, and a short chirp makes no smoke. Works for every tire of every vehicle. Off: only counts how long it slides.", FLAG(o.tireHeat)},
    {SIMPLE, "Tires", "WarmUpSeconds", "Chauffe", "Tire Warm-Up", "Seconds of a normal burnout before the tires smoke fully.", .2f, 5, .1f, NUM(o.warmUp)},
    {SIMPLE, "Motion", "SimulationSpeed", nullptr, "Simulation Speed", "EXPENSIVE at high values. How fast the smoke moves, spreads and fades. 1 is real time, 0.25 is slow motion.", .1f, 3, .05f, NUM(o.speed)},
    {SIMPLE, "Motion", "Gravity", nullptr, "Gravity", "Multiplies the pull on the smoke. 1 is normal, 0 lets it float up, higher makes it heavy so it hugs the road.", 0, 4, .05f, NUM(o.gravity)},
    {SIMPLE, "Motion", "Buoyancy", nullptr, "Rise", "How strongly hot smoke rises.", 0, 3, .05f, NUM(r.Buoyancy)},
    {SIMPLE, "Motion", "TireRoll", "Roulement", "Tire Whirlpool", "How strongly a spinning tire catches the smoke and whirls it around the wheel and through the arch. 0 is none.", 0, 3, .05f, NUM(o.rolling_)},
    {SIMPLE, "Motion", "GroundRoll", nullptr, "Ground Roll", "How hard smoke hits the road and rolls away over it. 0 is none.", 0, 3, .05f, NUM(o.roll)},
    {SIMPLE, "Motion", "BurnoutJet", "Jet", "Burnout Jet", "How hard spinning tires throw smoke. The real speed follows the wheel spin.", 0, 15, .25f, NUM(o.jet)},
    {SIMPLE, "Motion", "CarWake", nullptr, "Drive-Through Wake", "How strongly a car that drives through smoke at speed drags it along and rolls it up. A swinging rear end sweeps it outwards. It never adds smoke. 1 is realistic, 0 is none.", 0, 3, .05f, NUM(o.wake)},
    {SIMPLE, "Motion", "WeatherWind", nullptr, "Weather Wind", "How strongly the game's own wind and gusts carry the smoke. 1 is true to the weather, 0 ignores it.", 0, 3, .05f, NUM(o.weather)},
    {SIMPLE, "Motion", "WindX", nullptr, "Extra Wind East / West", "Steady wind on top of the weather. Positive blows towards east.", -5, 5, .1f, NUM(r.WindX)},
    {SIMPLE, "Motion", "WindY", nullptr, "Extra Wind North / South", "Steady wind on top of the weather. Positive blows towards north.", -5, 5, .1f, NUM(r.WindY)},
    {SIMPLE, "Performance", "PerformancePreset", nullptr, "Performance Preset", "For slower graphics cards. 0 is Own Settings: uses the sliders below. 1 to 4 are High, Medium, Low and Very Low: they set resolution, distance, rays and quality for you, and your sliders come back when you choose 0.", 0, 4, 1, NUM(o.preset), PRESETS},
    {SIMPLE, "Performance", "Resolution", nullptr, "Smoke Resolution", "EXPENSIVE at high values. Share of the render resolution. Lower is faster and softer.", .2f, 1, .01f, NUM(o.resolution)},
    {SIMPLE, "Performance", "RenderDistance", nullptr, "View Distance", "How far from the camera smoke is drawn, in meters. New smoke is made within 80 m of your car. What you leave behind stays where it is until it fades.", 10, 1000, 10, NUM(r.RenderDistance)},
    {SIMPLE, "Quality", "CloseUpDetail", nullptr, "Fine Smoke Close to the Car", "EXPENSIVE. Works out the smoke around your car on cells half the size, so whirls and edges at the tires are finer. Costs GPU time only while your tires smoke.", FLAG(o.closeUp)},
    {ADVANCED, "Quality", "MeasuredCarShape", nullptr, "Measured Car Shape", "Learns the real shape of your car from the picture while it stands still, so smoke follows its hood, roof and bumpers. Off: a rounded body of the same size.", FLAG(o.carShape)},
    {SIMPLE, "Realism", "FindWallsAndCeilings", nullptr, "Find Walls and Ceilings", "Looks for walls, roofs and ceilings around your car, so smoke goes around them. Off: smoke acts as if you are in the open, goes through walls and does not collect in garages.", FLAG(o.finder)},
    {SIMPLE, "Realism", "SmokeHitsWalls", nullptr, "Smoke Hits Walls", "Smoke piles up at walls and barriers near your car and slides along them. Does nothing while Find Walls and Ceilings is off.", FLAG(o.walls)},
    {SIMPLE, "Performance", "FineRaySteps", nullptr, "Smoke Ray Steps", "EXPENSIVE at high values. Steps used to draw nearby smoke. Lower is faster but grainier.", 16, 192, 4, NUM(r.FineRaySteps)},
    {SIMPLE, "Performance", "FarStepScale", nullptr, "Distant Step Size", "EXPERIMENTAL: hardly changes the smoke. Length of the steps through distant smoke. Higher is faster but rougher.", .6f, 4, .05f, NUM(r.FarStepScale)},
    {SIMPLE, "Performance", "LightRayLength", nullptr, "Light Ray Length", "How far light is followed through the smoke, in meters. Shorter is faster, but smoke farther off no longer casts a shadow.", 3, 90, 1, NUM(o.lightLength)},
    {SIMPLE, "Performance", "LightRayDetail", nullptr, "Light Ray Detail", "EXPERIMENTAL: hardly changes the smoke. How finely light is followed through the smoke. Lower is faster and gives rougher shadows.", .25f, 1, .05f, NUM(o.lightDetail)},

    // ------------------------------------------------------------ Advanced: fine tuning
    {ADVANCED, "Emission", "MovingEmission", nullptr, "Amount While Moving", "Multiplies the smoke amount when the car is moving.", .1f, 2, .05f, NUM(r.MovingEmission)},
    {ADVANCED, "Emission", "FadeInSeconds", "Montee", "Fade-In Time", "Seconds for the smoke to build up. Higher is more gradual.", .02f, 3, .01f, NUM(o.climbing)},
    {ADVANCED, "Emission", "WarmUpCurve", nullptr, "Warm-Up Curve", "Shape of the warm-up. Higher keeps cold tires cleaner for longer.", .5f, 3, .05f, NUM(o.curve)},
    {ADVANCED, "Emission", "MaturationSeconds", nullptr, "Thickening Time", "Seconds for fresh smoke to thicken after leaving the tire.", .1f, 1, .01f, NUM(r.MaturationSeconds)},
    {ADVANCED, "Emission", "YoungSmoke", "Naissante", "Fresh Smoke Haze", "Thin haze visible right at the tire.", 0, .3f, .005f, NUM(o.growing)},
    {ADVANCED, "Emission", "SourcePulse", nullptr, "Puff Strength", "EXPERIMENTAL: hardly changes the smoke. Makes the smoke come out in puffs instead of evenly.", 0, .6f, .01f, NUM(r.SourcePulse)},
    {ADVANCED, "Emission", "SourceWidth", nullptr, "Source Width", "EXPERIMENTAL: hardly changes the smoke. Width of the spot where smoke starts.", .5f, 1.8f, .05f, NUM(r.SourceWidth)},
    {ADVANCED, "Emission", "SourceLength", nullptr, "Source Length", "EXPERIMENTAL: hardly changes the smoke. Length of the spot where smoke starts.", .5f, 2, .05f, NUM(r.SourceLength)},
    {ADVANCED, "Tires and Car", "WheelSwirl", nullptr, "Wheel Spin Drag", "How strongly spinning wheels carry the air around.", 0, 3, .05f, NUM(r.WheelSwirl)},
    {ADVANCED, "Tires and Car", "WheelRadius", nullptr, "Swirl Radius", "Radius of the air spun by the wheel, in meters.", .2f, .9f, .01f, NUM(r.WheelRadius)},
    {ADVANCED, "Tires and Car", "WheelSwirlWidth", nullptr, "Swirl Width", "Width of the air spun by the wheel, in meters.", .12f, .8f, .01f, NUM(r.WheelSwirlWidth)},
    {ADVANCED, "Tires and Car", "WheelWake", nullptr, "Wheel Wake", "Curling air left behind each wheel.", 0, 3, .05f, NUM(r.WheelWake)},
    {ADVANCED, "Tires and Car", "BodyProtection", "Carrosserie", "Keep Off Bodywork", "EXPERIMENTAL: hardly changes the smoke. 1 keeps smoke from showing over the car body, 0 lets it.", 0, 1, .05f, NUM(o.body)},
    {ADVANCED, "Tires and Car", "TireLog", nullptr, "Tire Log", "Only for finding faults. Writes ten times a second what every tire of your car and of the three nearest vehicles does, and why it smokes, into Fluid Smoke Dynamics Tires.csv next to the settings.", FLAG(o.tireLog)},
    {ADVANCED, "Tires and Car", "TrafficStrength", nullptr, "Other Cars", "EXPERIMENTAL: hardly changes the smoke. How much other cars push the smoke. 0 ignores them.", 0, 2, .05f, NUM(r.TrafficStrength)},
    {ADVANCED, "Air Movement", "TurbulenceScale", nullptr, "Turbulence Size", "Size of the swirls. Higher is larger.", .4f, 3, .05f, NUM(r.TurbulenceScale)},
    {ADVANCED, "Air Movement", "MotionSpeed", nullptr, "Turbulence Speed", "How fast swirls and details change.", 0, 3, .05f, NUM(r.MotionSpeed)},
    {ADVANCED, "Air Movement", "Vorticity", nullptr, "Curl Sharpness", "Keeps small curls alive.", 0, 3, .05f, NUM(r.Vorticity)},
    {ADVANCED, "Air Movement", "AirDrag", nullptr, "Air Drag", "How quickly moving smoke slows down and follows the wind.", .3f, 3, .05f, NUM(r.AirDrag)},
    {ADVANCED, "Air Movement", "HeatLifetime", nullptr, "Heat Lifetime", "EXPERIMENTAL: hardly changes the smoke. Seconds the smoke stays hot and keeps rising.", .5f, 6, .1f, NUM(r.HeatLifetime)},
    {ADVANCED, "Air Movement", "HeightTrim", nullptr, "Height Fine-Tune", "Multiplies the chosen Smoke Height. Low still never goes above a foot.", .5f, 1.5f, .05f, NUM(o.trim)},
    {ADVANCED, "Air Movement", "UpperLift", nullptr, "Trail Lift", "EXPERIMENTAL: hardly changes the smoke. How much the trail left on the road keeps rising.", 0, 2, .05f, NUM(r.UpperLift)},
    {ADVANCED, "Air Movement", "PressureSteps", nullptr, "Pressure Steps", "EXPENSIVE at high values. Accuracy of the air simulation. Higher costs more GPU time.", 8, 64, 2, NUM(iter)},
    {ADVANCED, "Detail", "BillowContrast", nullptr, "Edge Contrast", "Higher gives sharper edges, lower gives softer haze.", .25f, 3, .05f, NUM(r.BillowContrast)},
    {ADVANCED, "Detail", "DetailScale", nullptr, "Detail Scale", "Higher gives finer wisps.", .4f, 2, .05f, NUM(r.DetailScale)},
    {ADVANCED, "Detail", "DetailStrength", nullptr, "Detail Strength", "How visible the fine wisps are.", 0, 1.5f, .05f, NUM(r.DetailStrength)},
    {ADVANCED, "Detail", "SurfaceSoftness", nullptr, "Contact Softness", "Softens the smoke where it touches the road or a car, in meters.", .03f, .6f, .01f, NUM(o.softness)},
    {ADVANCED, "Game Lighting", "WorldLight", nullptr, "World Light", "Strength of the game's light on the smoke. 1 is true to the scene.", 0, 3, .05f, NUM(o.worldLight)},
    {ADVANCED, "Game Lighting", "Reflections", nullptr, "Smoke Reflections", "Shows the smoke in wet roads and car paint. 0 is off.", 0, 1, .05f, NUM(o.reflections)},
    {ADVANCED, "Light and Color", "TintRed", nullptr, "Tint Red", "Red share of the smoke color.", 0, 1, .01f, NUM(o.colour.x)},
    {ADVANCED, "Light and Color", "TintGreen", nullptr, "Tint Green", "Green share of the smoke color.", 0, 1, .01f, NUM(o.colour.y)},
    {ADVANCED, "Light and Color", "TintBlue", nullptr, "Tint Blue", "Blue share of the smoke color.", 0, 1, .01f, NUM(o.colour.z)},
    {ADVANCED, "Rendering", "OldSmokeQuality", nullptr, "Old Smoke Quality", "EXPERIMENTAL: hardly changes the smoke. Quality of smoke older than the Quality Drop-Off, as a share of fresh smoke.", .1f, 1, .05f, NUM(o.oldQuality)},
    {ADVANCED, "Rendering", "GpuBudget", nullptr, "GPU Budget", "Milliseconds of GPU time the smoke may use per frame. Quality drops by itself above this.", 1, 15, .5f, NUM(o.budget)},
    {ADVANCED, "Rendering", "SleepSeconds", nullptr, "Clear After", "Seconds after the last slide before all smoke is cleared and the simulation stops.", 5, 60, 1, NUM(o.sleeping)},
    {ADVANCED, "Rendering", "AfterDLSS", "ApresDLSS", "Add Smoke After DLSS", "Off adds the smoke before DLSS. Try On if the smoke smears.", FLAG(after_dlss)},
    {ADVANCED, "Rendering", "SmoothGradients", nullptr, "Remove Color Banding", "Keeps dark smoke smooth at night instead of breaking up into steps of color.", FLAG(o.deband)},
    {ADVANCED, "Rendering", "Debug", nullptr, "Debug View", "Shows the measured scene light in the top left corner.", FLAG(o.debug)},
    {ADVANCED, "Rendering", "ShowCeilings", nullptr, "Show Ceilings", "Only for finding faults. Draws what the mod knows around your car: ceilings green, another floor of the building blue, walls and pillars orange. Yellow is less certain: found without the game's rays. Walls are looked for while there is smoke.", FLAG(o.showCeilings)},
};
#undef NUM
#undef FLAG
inline constexpr size_t SETTING_COUNT = std::size(SETTINGS);

inline float get_value(const Setting& s, Conf& c) { return s.flag ? (s.flag(c) ? 1.f : 0.f) : s.num(c); }
inline void set_value(const Setting& s, Conf& c, float v)
{
    if (!std::isfinite(v)) return;
    if (s.flag) s.flag(c) = v > .5f;
    else s.num(c) = std::clamp(s.names ? std::round(v) : v, s.lo, s.hi);
}

// Settings missing from the text keep their defaults.
// The mod was called Volumetric Drift Smoke before 3.7. Its settings carry on under the new name; the old file stays as it is.
inline std::filesystem::path settings_file(const std::filesystem::path& folder)
{
    const auto p = folder / L"Fluid Smoke Dynamics.ini", old = folder / L"fumee_drift.ini";
    std::error_code e;
    if (!std::filesystem::exists(p, e) && std::filesystem::exists(old, e)) std::filesystem::copy_file(old, p, std::filesystem::copy_options::skip_existing, e);
    return p;
}
// Up to 4.1.11 sand shared these with dirt. A file from then sets both, so its look stays the same.
inline const char* came_from(const char* key) { return !strcmp(key, "SandDustWeight") ? "DustWeight" : !strcmp(key, "SandColor") ? "GroundTint" : nullptr; }
inline Conf parse_ini(std::istream& in, bool* before_3 = nullptr)
{
    std::unordered_map<std::string, float> found;
    for (std::string line; std::getline(in, line);) {
        if (auto c = line.find_first_of(";#"); c != line.npos) line.resize(c);
        const auto eq = line.find('=');
        if (eq == line.npos) continue;
        std::string key = line.substr(0, eq), text = line.substr(eq + 1);
        std::erase_if(key, [](unsigned char x) { return std::isspace(x); });
        char* end;
        const float v = std::strtof(text.c_str(), &end);
        if (end != text.c_str()) found[key] = v;
    }
    Conf c;
    for (const Setting& s : SETTINGS) {
        auto i = found.find(s.key);
        if (i == found.end() && s.old_key) i = found.find(s.old_key);
        if (const char* k = i == found.end() ? came_from(s.key) : nullptr) i = found.find(k);
        if (i != found.end()) set_value(s, c, i->second);
    }
    // Files from before 3.0 set the brightness against the old, invented light. With the light of the game, 1 is right. 3.0 to 4.1.6 wrote GameLighting, 4.2 and later write GameLamps.
    const bool old = !found.contains("GameLighting") && !found.contains("GameLamps");
    if (old) c.r.SmokeBrightness = 1;
    if (before_3) *before_3 = old;
    return c;
}

// The performance presets. They replace the quality settings; everything about the look of the smoke stays the player's.
inline Conf with_preset(Conf c)
{
    struct P { float res, dist, steps, far_step, length, detail, quality, old, budget, iter, reflections; };
    static constexpr P T[] = {{.6f, 80, 96, 1, 60, 1, 1, .35f, 8, 24, 1},
                              {.5f, 70, 72, 1.4f, 40, .75f, .75f, .3f, 6, 16, 1},
                              {.4f, 55, 48, 2, 20, .5f, .5f, .25f, 4, 12, 0},
                              {.3f, 40, 28, 3, 8, .35f, .35f, .2f, 3, 8, 0}};
    const int i = int(c.o.preset + .5f) - 1;
    if (i < 0) return c;
    const P& p = T[std::min(i, 3)];
    c.o.resolution = p.res;
    c.r.RenderDistance = p.dist;
    c.r.FineRaySteps = p.steps;
    c.r.FarStepScale = p.far_step;
    c.o.lightLength = p.length;
    c.o.lightDetail = p.detail;
    c.o.quality = p.quality;
    c.o.oldQuality = p.old;
    c.o.budget = p.budget;
    c.iter = p.iter;
    c.o.reflections = std::min(c.o.reflections, p.reflections);
    return c;
}
// What "MAX Realism" stands for. The player's own settings are not changed.
inline Conf effective(Conf c)
{
    if (!c.o.maxReal) return with_preset(c);
    c.o.worldLight = c.o.reflections = c.o.sunStrength = 1;
    c.o.colour = {1, 1, 1};
    c.o.resolution = std::max(c.o.resolution, .8f);
    c.o.quality = std::max(c.o.quality, 1.5f);
    c.o.dropoff = std::max(c.o.dropoff, 6.f);
    c.o.oldQuality = std::max(c.o.oldQuality, .6f);
    c.o.budget = std::max(c.o.budget, 8.f);
    c.r.SmokeBrightness = 1;
    c.r.ShadowStrength = 1;
    c.r.FineRaySteps = std::max(c.r.FineRaySteps, 128.f);
    c.r.DetailStrength = std::max(c.r.DetailStrength, 1.f);
    c.r.FarStepScale = std::min(c.r.FarStepScale, 1.f);
    c.iter = std::max(c.iter, 32.f);
    return with_preset(c);
}
}

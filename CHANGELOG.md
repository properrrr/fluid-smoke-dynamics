# Changelog

## 4.1.14-proper.1

- Added a VISE camera fallback for DLSS with Ray Reconstruction disabled.
- Replaced the VISE settings pages with a standalone panel for live adjustments while driving.
- Added autosave, session undo, default restoration and adjustable panel scale.
- Bundled both plugins and both settings files in a drag-and-drop ZIP.

## Upstream history

This fork uses the 4.1.14 engine. The 4.1.15 entry below documents the upstream VISE menu.

## 4.1.15

- The menu is reorganized. The Simple page holds what most players change: Main, Presets, Smoke Look, Dust and Snow, Light, Other Vehicles. Everything else is on the Advanced page. Settings that can cause trouble are under Experimental, settings that hardly change the smoke are last, under Little Effect.
- No setting was added, removed or renamed, and saved settings are kept. The smoke looks the same as in 4.1.14.
- "Restore Defaults" still resets only its own page, so it now covers the settings that moved to that page.

## 4.1.14

- Presets for dirt, sand and snow set only shape, amount and thickness. They no longer touch "Ground Color in Smoke", "Sand Color in Dust" or "Brown Dirt Under Grass": the color always comes from the ground.
- The tire smoke preset no longer sets tire smoke on dirt, mud, sand, gravel, grass and snow. OLD put white smoke there that hid the dust.
- Fixed: when the game reported snow, dust was white on every ground (since 4.1.12). Where the ground behind the tire is bare earth, the dust now takes its color.

## 4.1.13

- "Lamps From The Game" is off by default and marked EXPERIMENTAL: it makes the smoke flicker at night.
- New: "Sun Shaft Fade". Sun shafts and shades in the smoke fade in and out instead of jumping. Turning the camera does not make them lag.
- Fixed: with a low sun the sunlight in the smoke dropped out and came back whenever the game's light data could not be read for a moment, or the shadow image was in doubt for a few pictures. Such gaps are bridged, and what is left fades.

## 4.1.12

- New: a preset each for Tire Smoke, Dirt Dust, Sand Dust and Snow. Changing one never changes the others. "All Presets" sets all four at once and shows "Mixed" when they differ.
- New: tires throw up snow on snow and ice, and only there. It is white, heavy and falls back quickly, in the same light as the smoke. It has its own amount, thickness and linger.
- New: "Sand Dust Weight" and "Sand Color in Dust". Sand shared these with dirt before.
- The OLD preset only changes the look now. It no longer turns features off.
- Descriptions now say which settings are EXPENSIVE (they cost the most GPU time) and which are EXPERIMENTAL (they hardly change the smoke).
- Your settings stay as they are when you update.

## 4.1.11

- Fixed: at night, while standing still in front of lamps, walls and ceilings of the game could flash in color for a single picture. An old recorder for lamp light switched on a debug drawing by mistake, up to 24 times a game. The recorder is gone, and with it the files "Fluid Smoke Dynamics Beam".
- Code nothing uses any more is removed.

## 4.1.10

- Fixed: lamps and lamp shadows flickered at night. How bright the game's lamps look in the picture is measured on the road, and every passing car upset that measurement, for all lamps at once. Now it is measured only under fixed lamps, away from car light and shadows, over several seconds.
- Fixed: headlights flashed in the smoke as a wide glow the game does not have, whenever a car dropped out of one of the game's two lists of lamps. A lamp now keeps the beam the game gave it. A lamp on a moving car that the game has not described gives no light.
- Fixed: a car's headlights coming or going changed the strength of the street lamps in the smoke.

## 4.1.9

- Fixed: smoke flickered at night when cars drove by. The game's list still holds the headlights of a driving car at up to ten places where the car no longer is, and each of them lit the smoke and pushed street lamps out. Now only the place where the car really is counts.
- Fixed: sun and moon, and with them the shadows in the smoke, were nearly always missing. The mod checks whether the game's shadow image fits the picture, and with a low sun it threw the right image away.
- The game's sun and moon are read far more reliably while time passes.

## 4.1.8

- Lights of driving cars no longer flicker in the smoke, count twice or trail behind the car.
- Sun and moon no longer blink in the smoke when a reading fails for a moment.
- Headlights and flashlights have no beam in the smoke for now: the game's list does not say what their beam looks like, and none is made up. What they light on the road and on walls still shines on the smoke.
- The sun and the moon light the smoke now, with a switch and a strength on the Simple page under Realism. Direction, color, strength and shade come from the game itself: smoke is bright in the sun, glows with the sun behind it and is dark in the shade of houses, trees and cars. The edges of a shade get softer with distance, as with the real sun.
- Smoke throws its shadow away from the sun, not only straight down.
- If the game does not give this light, or it is not known yet how strong it is in the picture (dusk, dark places), the smoke gets no direct sun or moon. Nothing is guessed. The log notes the brightness there.
- Switching the mod off and on throws away all smoke, haze and measured light, so nothing broken can stay.
- New light at night, Lamps From The Game: headlights, street lamps and other lights come from the list the game itself keeps. Their light fades on its way through the smoke, looks different from each side, and is blocked by cars, people, walls and ceilings.
- The old, guessed light is gone: the guessed sun with Sun Shafts and World Shade in Smoke, and the guessed Flashlight and Headlight Beams. Their settings are gone from the menu, and so are Use Game Lighting, Scene Light, Scene Color and the light direction. Settings files of older versions still work.
- New switch, Find Walls and Ceilings, on the Simple page above Smoke Hits Walls. Off: nothing is looked for, everything found is forgotten, and smoke acts as if you are in the open. Presets and MAX Realism leave it alone.
- Fixed: after a long burnout in a closed place, smoke could multiply next to walls until it filled the place as a solid block. This came in with 4.1.6.
- Smoke you leave behind stays where it is until it fades. Before, it was cut off about 80 m behind you.
- The light and dark sides of the billows come from the smoke that is really in the way of the light. Before, a part of them was painted on. By day the smoke looks softer until the sun is in.

## 4.1.7

- Fixed: after a long burnout in a closed place, smoke could multiply next to walls until it filled the place as a solid block. This came in with 4.1.6.

## 4.1.6

Switches
- Effects that are not perfect yet have their own switch. All three are off by default and in every preset, and MAX Realism no longer changes them. They are on the Simple page under Realism.
- Flashlight and Headlight Beams, with Beam Strength below it.
- Sun Shafts (God Rays), with Sun Shaft Strength below it. This was Light Shafts on the Advanced page.
- World Shade in Smoke: carries the shadows on the road up into the smoke. Off, the smoke gets smooth light without hard edges, still darker under roofs and beside houses.
- Switched off, they are not drawn and cost no time on the graphics card. Underglow stays the same without the beams.
- Settings files of older versions still work. The switches start off, a strength you had set is kept, and Bring Back Earlier Own Settings brings the switches back too.

Ceilings and walls
- Walls, pillars, barriers and overhangs are found up to 15 m away, also in the open and without a ceiling above. Before it was 9 m. Smoke can pass under what begins higher up.
- What was found stays known when you drive on, and goes when something is really gone, like a door that opens.
- Beams, pipes and lamps under a ceiling no longer make holes in it.
- Ceilings close to the car are found too, not only the one above it.
- No answer yet from the game is no longer taken for "no roof". The mod asks again and tries more ways to ask. A ceiling that was found stays until the game says it is gone or you are far away.
- When the game gives no answers at all, the mod looks for the lowest ceiling above the car by itself, and finds walls in the picture.
- Buildings with several floors keep the floors apart.
- New: Show Ceilings, off by default, draws what was found. Ceilings are green, other floors blue, walls orange, less certain ones yellow.
- The log says once a minute how the questions about roofs and walls were answered.

Still not perfect
- Some ceilings and walls are still missed.
- The direction of the sun is only estimated. Sun Shafts and World Shade can be wrong when they are switched on.
- Headlight beams are guessed from the light on the road. They can be wrong, come late, or be far too bright near underglow.
- At a low frame rate, more smoke stays in the air after a long burnout on the spot than at 60 frames per second.

## 4.1.5

- Tires smoke by the rubber that is really burned: how fast the tread slides over the road, the weight on that tire and how hard the ground holds it.
- Weight moves between the tires when a vehicle brakes, speeds up or turns.
- Scuffing in a fast turn warms a tire but no longer makes a plume. Once a tire grips again its smoke ends within half a second.
- Front wheels no longer smoke because of a wrong or old steering angle.
- Tire marks glow as much as rubber was burned.
- When roofs cannot be read, the mod tries again later.
- Smoke no longer flickers when the wheels are read badly. One wrong or missing reading changes nothing, a change of the source does not jump, and a fast wheel is read correctly at few frames per second.
- Smoke is about as thick at 16 frames per second as at 60.
- While tires skid, the log says every 10 seconds how the wheels were read and how many pictures had smoke.
- New: Tire Log, off by default.

## 4.1.4

- New at the top of the Simple page: Smoke Preset. Realistic is the default and the same as Restore Defaults. Strauss Zelnick makes big, soft smoke that rises high and thins out slowly. OLD comes close to version 2.3. Own Settings are your own sliders.
- A preset fills in the sliders. Change one, and it becomes Own Settings. Your own values are kept in the settings file and come back when you choose Own Settings, also after a restart.
- Presets only change the look. On/off, hiding the game's smoke, Performance Preset, resolution, view distance, ray steps, quality, GPU Budget and wind set by hand stay as they are. MAX Realism, while on, overrides parts of a preset.
- An update keeps your settings and shows Own Settings, or the preset they are the same as. The recommended settings are now Realistic.
- New button on the Simple page: Bring Back Earlier Own Settings, for when a slider changed inside a preset, or Restore Defaults, replaced them.
- Windows shows the version, the product name and a description of both .asi files under Properties, Details.

## 4.1.3

- Smoke under a roof, like at a gas station, is no longer brighter than smoke in the open sun. The direction of the sun was sometimes found far too low there, and that made its light several times too strong. The time of day now sets how low the sun can stand.
- Puddles no longer make the sunlight on the smoke too strong. Ground that is in the sun and mirrors the sky as well counts little when the sun is measured.

## 4.1.2

- The smoke no longer takes on the color of car paint. Light is no longer measured on vehicles, chrome, glass and other shiny surfaces, only on the road and on plain walls. What such surfaces mirror is tinted, and no calculation takes that out.
- No more upright streaks in the smoke near damp or shiny ground. Puddles that mirror the sky were taken for spots in the sun, and the gaps between them were drawn out into long stripes of shade. Under a roof, the roof now decides how high the shade reaches, not the car or the post below it.
- Smoke under a car and in its wheel arches gets only the light from the sky that comes in there. It used to shine behind the dark sill with a hard, straight edge.

## 4.1.1

- Much less time on the game's script thread. Checking the wheel data took milliseconds in the game's huge memory blocks; now it takes the same short time everywhere. Looking for the game in memory at the start runs in the background.
- Walls, roofs and openings are no longer given up on because the time for them had run out before a single check was made.
- Traffic that only brakes or drives off no longer smokes. The game turns the wheels of such cars all alike and a little late. Real wheelspin, locked wheels and slides still smoke.

## 4.1
Tires
- Scooters no longer smoke while they ride. The mod learns the real size of every wheel, from 12 cm to over a meter, and until it knows one, rolling never counts as wheelspin.
- The front tire of motorbikes, scooters and bicycles no longer smokes in turns, however far the bike leans. It smokes when the brake locks it or nearly does, and a little in a fall. A locked front tire smokes in a stoppie as well.
- How wide the smoke starts and how much there is depends on the part of the tire that rubs the road: a scooter gives a thin stream, a truck a wide one. Dust, hot tracks and heat follow. The width is estimated from the kind, size and weight of the vehicle, as the game does not tell it. A normal car is as before.
- Every tire is judged on its own: wheelies, bikes that lean, trailers, trikes, quads. Planes give a short puff at each tire when they touch down. Nothing comes from boats, trains, helicopters on skids, missing wheels or bare rims.
Buildings
- The mod finds roofs, walls and openings around the smoke. Inside there is no rain and only as much wind as comes in. Smoke collects under the ceiling, becomes an even haze that fills the room, and leaves through open doors and windows, never through walls. Under roofs without walls, wind blows through.
- Session Haze now exists only in closed air. Outside, smoke thins out and is gone.
- Light dust from dirt hangs in the air and drifts for a while, gravel drops fast. Driving and sliding on dirt raises about twice as much dust, sliding on sand more than twice as much.
Light
- Smoke near lamps no longer flickers: how sure the mod is of a lamp no longer changes how bright it is. Lamps switch on and off in the smoke in under a tenth of a second.
- The box on the road around cars with underglow is gone: its shadow fades out with the same falloff as the light.
Menu
- New: "Underglow Shadow", "Maximum Lifetime". "View Distance" goes up to 1000 m.
Speed
- A long burnout costs the graphics card about 15 % less, the view from inside the car about 20 % less.

## 4.0
Fixed
- Parked cars that smoked for no reason. Vehicles have an ID of 16 bytes and the mod only looked at the first 8, so cars that share those were taken for one car. The full ID counts everywhere now, also for your own car. A wheel that stands still with a stuck or jumping speed, a car without a driver and a car with its engine off no longer smoke.
- Smoke follows the speed of the game: slow motion slows smoke, heat, haze, dust and hot tracks down with it, and leaves about as much smoke as normal speed.
- Pause: smoke, heat, haze, hot tracks and dust stand completely still at once, also in launchers that stop the mods while the game is paused. The camera can still move around them, and nothing jumps or starts anew when the game goes on.
- Closing the game: the mod could crash while the game shut down, and the last lines of its log were lost.
- A tire on a person or an animal makes no smoke or dust and leaves no hot track. The other tires go on.
- Tire Heat was too strict for drifts. A medium drift smokes after about 1.5 seconds, a light one gives thin smoke after about 2.5, and both hold. Burnouts and lockups are as before. With Tire Heat off nothing changed.
Light
- Headlight beams take the real color of the headlights, blue and red as well, once the camera has seen the road they light. Their shape is as in 3.9. Color and strength are measured once for each car and remembered, so beams no longer flicker or go out when you look away. They fade out softly up to 80 m, for up to six lights at once. Broken lamps and lamps that are off give no beam.
- Underglow fades with real distance, round about the car and upwards. Before, it ended in a box with a flat top. It fades out from 24 to 40 m from the camera instead of ending at 35 m, and goes over softly from one car to the next.
- Light Shafts are off by default, also with MAX Realism. The game tells neither where the sun is nor what blocks it, so they changed when the camera turned. The shade of houses and cars stays, whether they are on or off.
Speed
- The mod asks the game about a quarter as many questions per frame, and spreads slow ones over several frames.
- Fewer peaks on the graphics card: measuring the light is shared out evenly instead of holding everything up in every fourth picture.
- The log shows once a minute what each part costs the game, and names every spike.
- The log names the launcher the game runs in.

## 3.9
- Fine smoke close to the car: a box of 8 x 8 x 3 m around your car is worked out on cells of 6 cm, half the size of before, with its own finer light. Smoke rolls out of the wheel arches in streams with real edges instead of an even fog. "Fine Smoke Close to the Car" turns it off.
- Smoke hits walls: the mod asks the game what stands around your car. Smoke piles up at walls and slides along them, and spills over low barriers. "Smoke Hits Walls" turns it off.
- The shape of your car is measured from the picture while it stands still, so smoke follows its real hood, roof, trunk and bumpers. Before, every car was a rounded body. "Measured Car Shape" on the Advanced page turns it off.
- Air pressure takes about a third of the steps it did and is still closer to the exact result.
- Donuts and slides stir the smoke: every part of the body pushes at its own speed, so a swinging rear sweeps smoke outwards, and it curls in behind the car. Uses the Drive-Through Wake slider; driving straight is unchanged.
- Fixed other cars smoking in sharp turns. Any tire moving sideways faster than 1.3 m/s counted as skidding, which at 90 km/h is just 3 degrees of normal tire flex. Tires now have one grip limit for cornering, wheelspin and braking together, and only sliding beyond it makes heat and smoke. Drifts, burnouts and spin-outs smoke as before.
- Dust stays dust. A tire that rolled from dirt or gravel onto asphalt gave off its last dust as white tire smoke. Burning rubber and dust are now two separate amounts for every tire, and dust keeps the color and weight of the ground it came from.
- Only burning or spinning rubber throws a jet of smoke; rolling dust no longer does.
- New slider: Other Vehicles' Dust Amount.
- New slider: Smoke Color Temperature, from -1 (cool) to 1 (warm). At 0 smoke takes its color only from the light of the game; the fixed blue tint on thin smoke is gone.
- The log now notes hard turns and skids of other vehicles, wheel by wheel.
- Fixed other cars pluming smoke without skidding when they drove through smoke that was already in the air. The mod made the smoke behind a moving car grow; now a car only moves the smoke it meets.
- Fixed fine stripes in the smoke, where it flipped from one cell to the next.
- Fixed a read of measured values while they were being written. It did no harm on the cards tested, but it was not allowed.

## 3.8
Tires
- Wheel tracking now reads the game's own record of every wheel, of every vehicle, and cannot be turned off. In 3.7 it could fail in the game, and then smoke only came from the rear tires. The bones of the wheels are the second source; they were read in the wrong unit before, which is why 3.7 failed.
- Tire Heat: a tire has to get hot before it smokes. Harder skids heat it faster, rolling cools it, and tires that were used hard smoke again sooner. Short chirps and gentle slides make no smoke.
- Other vehicles make much less smoke, by the same heat, and it no longer chases them when they drive off after a burnout. Other Vehicles' Smoke Amount sets how much (0.6 of yours by default).
- Underglow lights the smoke, under your car and the nearest other one. Its color and strength are measured from the glow on the road, so a car without underglow adds nothing. The body and wheels cast shadows. "Underglow in Smoke" sets how much.
- Headlights light the smoke all the way through: things in front of a beam no longer cut it, and headlights whose light on the road is out of view count too, as strong as those measured before.
- Small dark spots on the road no longer send shafts of shade up through the smoke. Only long shadows of tall things do.
- Vehicles the game keeps hidden no longer smoke or leave a car-shaped hole in the smoke. Parked cars without a driver, and cars the game has stopped moving, no longer make tire smoke either.
Look
- Thick smoke no longer piles up to glowing white. It could get brighter than white paper in the same light; now it has a limit (Brightest Smoke). Smoke Layering chooses how layers add up: Natural, Veil or Classic (as in 3.7).
- Fixed streaks of false sunlight in smoke and dust. A car driving through the shadow of a building left a path where the mod believed the sun was shining. The mod could also never fill in ground hidden from the camera, because of a wrong check of the map borders.
- Low Smoke and High Smoke have their own settings: density, brightness, edges, turbulence and lifetime. In between, and at Medium height, they mix.
Dust
- Dust no longer looks like brown tire smoke: it is thinner and softer, without billows. Amount, density and linger can be set for dirt, sand, gravel and grass, each on its own.
- Dirt dust hangs in the air much longer, at any height, so the wind can carry it off. Sand settles sooner and gravel drops fast.
- Dust no longer turns white as it spreads. Its base color was far paler than the ground, which showed once the sun got through the thinning cloud. It is now about as bright as the ground it came from.
- Every rolling tire kicks up dust, not mostly the rear ones (Dust From All Tires). Dust From Paved Roads adds a little on asphalt and the like; it is off by default.
- On grass the dust is the brown soil under it, not green (Brown Dirt Under Grass).
- The color is measured in the track right behind each tire (Color From Tire Tracks). Black rubber, shadows and a road next to the dirt are left out. Smoke from asphalt and other hard roads is never tinted.

## 3.7
- New name: Fluid Smoke Dynamics (was Volumetric Drift Smoke). The files, menu pages and settings file have the new name too. The installer carries your settings over and moves the old version, and the Light edition, into a backup folder.
- Hot tire tracks: the rubber your tires leave on the road keeps giving off low, dense smoke until it has cooled. The spot of a standing burnout gets hottest and smokes longest. Rain cools it sooner.
- New sliders on the Simple page, under Duration: Hot Track Smoke (how much, 0 is none) and Hot Track Time (seconds).
- Smoke comes from the tires that really skid. The mod measures how fast each wheel turns and compares that with the road under it: wheelspin, burnouts, slides and locked brakes, for front, rear and all-wheel drive, and for any further wheels of trucks. Before, it always came from the two rear tires.
- Other vehicles make tire smoke and dust too, by the same rules. Other Vehicles That Smoke sets how many at once (0 to 16, default 6), up to about 65 m away. It also works on foot. Close to your car their smoke has the full detail, farther off it is softer.
- Dust behaves like the ground it comes from, for every car: dirt floats and spreads; sand settles; gravel is thick, heavy and drops fast. Dust Weight sets how strongly (0 is as before).
- The color of dust is measured from the ground under each tire, as it is on screen, for every car. The material only decides whether dust flies up and how it moves. Built-in colors are only used until the ground has been seen. Only dust from loose ground takes that color: smoke from hard roads stays white, also where the two meet in one trail. Dust in the air is a little paler than the ground, as in real footage.
- Wet ground and wet tires never smoke (No Smoke on Wet Ground is now on by default). Under a bridge, roof or in a tunnel the road counts as dry, but the tires stay wet until spinning has thrown the water off: the harder they spin, the sooner.
- Faster with the same picture: working out the light of the scene is now spread over the graphics card instead of done in one long row. About 40 % less GPU time on the test bench.
- For slower graphics cards: Performance Preset (High, Medium, Low, Very Low), or set it yourself with Smoke Resolution (now down to 20 %), Smoke Visible Distance, Smoke Ray Steps, Distant Step Size, Light Ray Length and Light Ray Detail. All on the Simple page, under Performance.
- Smoke Ray Steps was called Close-Up Quality. It and Distant Step Size moved from the Advanced page.
- Fixed faint stripes in the smoke's shadow on the road at some resolutions, such as 50 %.

## 3.6
Light
- Light now goes through the smoke instead of coloring the whole cloud. The near side is bright, the far side dark, and thin smoke in front of a light glows.
- Flashlights and headlights that are switched on in the game light the smoke. Their strength and color are measured from the light they throw on the scene; a lamp that lights nothing adds nothing (Light Beams).
- The smoke casts a real shadow on the road, walls and cars, from the sun, the sky and lamps.
- "Shadows" now drives every smoke shadow, on the smoke itself and on the world, by the same rule. 1 is realistic, 0 is none.
- The shadow of a post or tree cuts a dark shaft through the smoke down to the road, also when the post is behind you.
- The direction of the sun is found much more exactly.
- Smoke gets whiter in cold weather.
Smoke
- New height: Uncapped. The smoke rises as far as its heat and the wind take it (up to 41 m over the road).
- High is softer, and spreads and clears more like 3.4.
- Session Haze: a light fog stays after a burnout session until it settles or the wind takes it. Session Haze Time sets how long.
- Ground Color in Smoke is far stronger (0 to 10, 3 is the default) and also colors dust from driving.
- Fixed straight cuts at the edge of thin smoke, and smoke and haze that ended abruptly.

## 3.5
- All smoke starts at the tires at every height. Low, Medium and High are no longer one picture stretched upwards: Medium settles around roof height, High keeps climbing and widens.
- A spinning tire catches smoke and whirls it around the wheel and through the arch (Tire Whirlpool). It replaces a swirl that was only drawn on.
- Removed every light the mod made up: headlights, street lamps, glows, Camera Light, Lights Through Smoke.
- Light shafts only come from things on screen that really block the sun. No more streaks from stains and dark patches on the road.
- Evening: smoke gets the low sun in its own color, also when it rises out of a shadow.
- Night: smoke takes the light of the place where it is, so it stays dark in a dark street next to a bright one. Less color banding (Remove Color Banding).
- Cars no longer leave a square hole. People and loose objects leave wakes.
- Dirt, sand and gravel color the smoke, and driving on them raises dust (Ground Color in Smoke, Dust From Driving).
- New: No Smoke on Wet Ground (off by default), Trail Linger, Smoke Visible Distance.
- Fixed horizontal ripples in thinning smoke.

## 3.4
The second 3.3 build. It still says 3.3 in the menu and the log; its changes are listed under 3.3.

## 3.3
- The light in the smoke is refreshed about 15 times a second. Smoke no longer keeps the color it had when it appeared.
- Headlights, tail lights and street lights show through the smoke as a bright core with a halo.
- Hard-edged beams and shadows in the smoke, from the sun, street lights and cars. The smoke no longer darkens the road under it.
- Thin smoke fades evenly instead of cutting from thick to clear.
- Smoke hits the road, spreads and rolls outwards. Its speed and direction follow wheel spin, throttle, wind and gusts.
- Fixed: smoke stopped at an invisible wall about 5.5 m from the car.
- Smoke Amount is now Asphalt Smoke Amount. Every other kind of ground has its own slider; dirt, mud, sand, gravel, grass and snow start at 0.
- Rain leaves less smoke on roads and turns loose ground to mud. Snowy weather covers every road.
- New: Drive-Through Wake, Ground Roll, Weather Wind (Simple); Light Shafts, Lights Through Smoke (Advanced). World Shadows is gone.

## 3.2
- Smoke Height is now Low, Medium or High. Low never goes above a foot. Medium is the default and reaches about the roof of the car. High goes well above it.
- New on the Simple page: Gravity and Simulation Speed. New on the Advanced page: Height Fine-Tune.
- Fixed bright specks at night when the camera is inside the smoke.
- The HeightScale setting of 3.0 and 3.1 is no longer used.

## 3.1
Checked against photos and video frames of real tire smoke:
- Smoke with the sun behind it glows; it used to be darker than smoke lit from the front.
- A low sun lights the smoke in full, not at the flat angle at which it reaches the road.
- The lower cloud is denser, so smoke near the tires hides what is behind it.
- Billows are as large as the cloud is high, with darker creases, instead of smooth blobs.
- Thin fresh smoke is slightly blue, thick smoke stays white.
- New Advanced setting: Camera Light, a light on the camera like a phone with its flash on. Off by default.

## 3.0
- The smoke is lit by the light the game computed for the surfaces around it, instead of one average color for the whole screen.
- Headlights, tail lights and brake lights of your car and the four nearest shine on the smoke and through it.
- The smoke casts shadows and shows in smooth surfaces.
- Smoke height is 25% of what it was, with a slider. New: dispersion, expansion and dispersion rates, quality, quality drop-off, GPU budget.
- New switches on the Simple page: Use Game Lighting and MAX Realism.
- The menu is a separate plugin, drift_smoke_menu.asi.

## 2.4
- Every setting is in the ViSE menu, split into Simple and Advanced. Changes are saved by themselves.
- Settings that were fixed in the code can now be changed: warm-up curve, contact softness, tint, light direction, pressure steps and the time before smoke is cleared.
- Everything is in English. Settings files with the old French names still work.

## 2.3
- Swirl only on the inside of the turn, and less obvious.
- The nearest cars act on the smoke, and it flows around parked cars.
- Installer works with Vodka's folder layout.

## 2.2
- Swirl with real volume on the side of the tire; smoke no longer passes over the bodywork.

## 2.1
- More realistic look (curls instead of balls), gradual build-up, smoke that rolls with the tire.

## 2.0
- First version: volumetric simulation connected to LMB's DLSS, stock smoke removed.


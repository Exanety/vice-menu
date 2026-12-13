# Weather (0.9.2)

Reported: the weather options "don't really apply or change". Read from game_scarlett_master.exe 1.0.2.1 (handler
RVAs from vicehook-main/data/natives-1794606036.json, disassembled with capstone) and from the game's weather.xml
(extract_weather.cmd).

## SET_WEATHER_TYPE (0x01F6A4A5A6E8B0E5, handler 0x3E920D0 -> 0x3E950F0)
Cells: `(hash, now, persist, overTime, float seconds, flags, p6)`.
1. hash -> type index (0x1CD5210): first the remap table (weatherremaptable: OVERCAST -> CLOUDS), then the type
   list (stride 0x38, name hash at +0). Not a type: returns -1 and the native does nothing.
2. `overTime && seconds > 0`: 0x2370EB0(index, seconds, 1): an override transition over time.
3. Otherwise:
   - `now && persist`: 0x2371E60(index, flags): previous = next = persistent = index, cancels transitions;
     flags bit 1 -> 0x1D906E0(index, 1): the clouds switch at once; bit 0 kept in a flag byte.
   - `now && !persist`: 0x2370C10(index, 0): finds the weather in the current cycle (0x2370A60) and jumps there;
     the cycle carries on. Not in the cycle: nothing happens (the second argument 0 = don't fall back).
   - `!now && persist`: 0x2371FA0: persistent index only.
4. `p6`: zeroes two globals afterwards (unknown).
Kerosene up to 0.9.1 (and ViceMenu) passed `(hash, TRUE, FALSE, TRUE, 0.0, FALSE, FALSE)`: the cycle jump. The
AM_ weathers aren't in weather.xml's cycle list (SUNNY x2, HIGHPRESSURE), so most picks did nothing, and the rest
were carried away by the cycle. Now: `(hash, 1, 1, 0, 0.0, 2, 0)`.

## The weather update (0x2370F50)
Skipped entirely while `_SET_WEATHER_TYPE_FROZEN` (0x247EEB5028B53208, byte 0xAB461D0) is set. The cycle step is
skipped while a persistent type is set (`cmp [0xAB461CC], 0; jns`). An override index (0xAB46418) is put into
previous and next every frame while >= 0 (CLEAR_OVERRIDE_WEATHER sets it to -1, then re-forces the persistent type).

## Clearing
CLEAR_WEATHER_TYPE_PERSIST: 0x2370C10(persistent, 1): back into the cycle at that weather; not in the cycle: a random
cycle weather over a transition, and the persistent index can stay set (cycle still stopped). Kerosene's Back to
Normal then sets that weather the cycle's way (now, !persist), which clears it.
_GET_FORCED_WEATHER(&persist, &other): the persistent type's hash (0 if none).

## Rain, wind
SET_RAIN(level) stores 0xAB46404; SET_WIND_SPEED(v >= 0) stores an override and sets its flag, v < 0 clears it;
SET_WIND_DIRECTION stores 0xAB46410. The game starts all of them at -0.01 (constant at 0x615ADE0, written by
0x15DDDF2): negative = the weather decides. Up to 0.9.1 the Rain list's "Off" set 0.0, which then kept rain off under
any weather until the game restarted.

## Weather types (weather.xml)
168 <WeatherTypes>: 16 classic (GTA V style: HIGHPRESSURE ... HAIL, SandStorm, CALIBRATION), 32 AM_ base weathers,
seasonal variants (_W, _Sp, _Su, _Au) and 13 AM_MISSION_ ones. make_weather_types.py writes src/weather_types.inc.

## Test
weather_test_lab.run.txt: sets eight weathers and logs what the game reports after 1 s and 8 s (`wstate`).

## Snow (0.9.2)
No weather type snows (HAIL's data is the only one with `Snow 1.0`) and no native sets the snow level. The level is
worked out every frame in 0x1F6D020: `override (float at 0xAB46408) >= 0 ? override : blend(prev.Snow, next.Snow)`
(type data +0x1C), written to 0xAB46208, which GET_SNOW_LEVEL returns and ~20 systems read (particles, a shader
variable 0x2812DA7A, ground deformation, audio). The game starts the override at -0.01 (the same constant as rain and
wind, 0x615ADE0) and nothing else writes it. Kerosene writes it after checking the PE timestamp and the 12 bytes of
0x1F6D020 (`sub rsp,28h; vmovss xmm0,[rip+08BD93DCh]`). Reported in the news (5 Dec 2026): a dataminer showed snow
on the ground with footprints and tyre tracks through another menu, so the game can draw it. Test:
snow_test_lab.run.txt (`wsnow LEVEL`).

## The loaded types and the snow weather (wdump, 7 Dec 2026)
- All 168 types are loaded (type 15 is CALIBRATION). The runtime remap table has 15 entries: the classic types go to
  the AM_ ones (CLEAR -> AM_Clear, OVERCASTDARK -> AM_Mixed_Heavy, THUNDER -> AM_Thunder_Storm...), and
  **HAIL -> AM_HAIL (0x796AD3D7), which doesn't exist**: setting hail does nothing. Hail is the only type whose data
  has snow, so it's the game's snow weather, switched off.
- CWeatherTypeData (matched against HAIL / CLOUDSCAPE_THICKLAYER / CLOUDSCAPE_CLEAR): +0x00 name hash, +0x04 Sun,
  +0x08 WindMin, +0x0C WindMax, +0x10 WindAngle, +0x14 WindDowndraft, +0x18 Rain, +0x1C Snow, +0x20 Fog,
  +0x24 CloudType, +0x28 MudWashSpeed, +0x2C SnowFillRate, +0x50 WindGustsChance, +0x60/64 gust speeds,
  +0x70/74 gust durations, +0x80.. fade ratios, +0xA0.. ripples, +0xC0.. ocean, +0x114 WeatherAccumulationRate
  (Clear: -0.5, drying), +0x118 MaxWeatherAccumulation, +0x11C MinWeatherAccumulation, +0x120/124 after movement,
  +0x128 VehSnowAccumulationRate, +0x12C VehMaxSnowAccumulation, +0x130 VehWetnessAccumulationRate, +0x134.. puddles.
- Snow = the remap entry pointed back at hail, HAIL's data set to the strength (Rain 0, Snow, SnowFillRate,
  accumulation and car snow up), HAIL forced, and the snow level override set. Off restores HAIL's data and the
  weather before.

## Falling snow and the final Snow (0.9.2, EXP)
- Season (snow test 4): SET_CLOCK_DATE works (months count from 0; the game started on 31/7/2019), but a winter date
  changed nothing on the ground. fallensnow.xml has per-season ground settings, but the coverage map
  (fallen_snow/texturegridinfo.meta) has only its fallback textures in this build: no full ground cover.
- All falling precipitation comes from the timecycle: each AM_ weather's W_MOD_precip_* module (rain probability,
  gpu_fx_density / heaviness). No snow module exists. W_MOD_misc_Hail (gpu_fx_hail 1) turns the drops into hail;
  no weather uses it. GET_RAIN_LEVEL stays 0 even in heavy rain, and SET_RAIN(1.0) drew nothing (snow test 3).
- SET_TRANSITION_TIMECYCLE_MODIFIER (0x0B7E27F3006D85F6, handler 0x3C16820 -> 0x43452A0) takes the modifier's
  name hash and a time: the script modifier. Snow test 5: heavy rain + W_MOD_misc_Hail = white falling pellets.
- Shipped (EXP): Snow = a precipitating weather (drizzle / rain / heavy rain by strength) + W_MOD_misc_Hail as the
  script modifier + the snow level override (+ gale wind for Blizzard). Rain = W_MOD_precip_* as the script
  modifier. The HAIL remap / data patch was dropped (the snow level alone does the same). Back to Normal also ends a
  persistent weather that's outside the cycle (the game's own weather from before, set the cycle's way).

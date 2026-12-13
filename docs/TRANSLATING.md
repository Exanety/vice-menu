# Translating Kerosene

*The translation system and the Simplified Chinese translation are by [xuanwoa](https://github.com/xuanwoa)
([pull request #15](https://github.com/ACDevkit/Kerosene/pull/15), 0.10.0).*

This guide describes how to maintain Kerosene's in-game translations. It is for human contributors and translation
agents working on locale files, not for translating the game's own files or identifiers.

## Locale files

The locale files are in `data/locales/`:

- `en-US.ini` lists every key with its English text: the translators' reference. The game takes English from the
  code and the data files themselves (so renaming something in `vehicles.txt` shows at once), and reads `en-US.ini`
  only to check that each translation keeps the same format placeholders.
- `zh-CN.ini` contains the Simplified Chinese overrides.

If a target-language key is missing, the English text is shown. A translation whose placeholders (`%d`, `%s`...)
don't match its `en-US.ini` entry, or that has a `%` and no `en-US.ini` entry, is skipped at load (the log says
which) and English is shown, because a mismatched placeholder would crash the game. The supported language values in `settings.ini` are `en-US` and `zh-CN`; an unsupported value
falls back to English.

Locale files are UTF-8 text files with one `key=value` entry per line. Lines beginning with `#` or `;` are comments.
Do not add duplicate keys.

## Key types

Keep the key exactly as it is. Translate only the value after the first `=`.

```ini
text.930D2F46E5093806=English (US)
name.category.Assault Rifles=Assault Rifles
name.vehicle.banshee=Bravado Banshee
name.weapon.0X0D8D730A=Revolver
name.animation.0XE7FE060B=Check Map (Female, Male)
name.wardrobe_item.0X12345678=Example item
```

The main domains are:

- `text.*`: menu text, descriptions, notifications and other runtime UI strings.
- `name.category.*`: menu categories and location hierarchy labels.
- `name.vehicle.*`: vehicle model display names. The model identifier is not translated.
- `name.ped.*`: ped/model display names. The model identifier is not translated.
- `name.location.*`: location display names keyed by stable location ID.
- `name.weapon.0X...`: weapon display names keyed by weapon hash.
- `name.animation.0X...`: animation display names keyed by animation hash.
- `name.wardrobe_item.0X...`: wardrobe item display names keyed by item hash.

Text keys are generated from the English source string. Name keys use a domain and a stable identifier. Do not
invent a new identifier just because the English wording is awkward; use the key already present in `en-US.ini`.

## Translation rules

1. Change only the translated value. Do not modify keys, hashes, model names, location IDs, coordinates or search
   identifiers.
2. Preserve every format placeholder exactly, including `%d`, `%s`, `%.1f`, `%02d` and `%%`.
3. Keep brand names, weapon models, fictional company names, character names and other proper nouns unchanged unless
   a reliable official or established reference provides a consistent Chinese name.
4. Do not translate internal identifiers such as `Animals Mammal scenario XXXXXXXX` by guessing. Leave the value
   absent when the English meaning is not reliable.
5. Prefer English fallback over a speculative translation. A missing value is a deliberate and valid state.
6. Use consistent terminology across the file. For example, do not translate the same UI action as both “添加” and
   “加入” without a contextual reason.

For GTA VI-specific names, record the source and confidence in your external translation notes. Do not put comments,
source URLs or review markers into the displayed value itself.

## Adding a new runtime string

When source code needs a new translatable UI string:

1. Add the English text to the lookup path through `i18n::tr("...")` or the appropriate `i18n::name(...)` call.
2. Add the corresponding English key to `data/locales/en-US.ini`: `text.` and the FNV-1a 64-bit hash of the English
   text in upper-case hex (`textKey` in `src/i18n.cpp`). Required when the text has a `%` placeholder, or its
   translation won't load.
3. Add a translated value to the target locale when it is known.
4. Keep the English fallback working if the target value is omitted.

Do not put translated text into model names, hashes, location IDs or other game-facing data files.

## Validation and local testing

From the repository root, run:

```powershell
python tools/validate_locales.py
cmd /c build.bat
```

The locale validator checks file format and verifies that text placeholders match the English source. The build writes
`build/Kerosene.asi`; it does not create a release package and does not require `ViceHook.dll` to be shipped.

For an in-game check, copy `build/Kerosene.asi` and the repository's `data/` folder as `Kerosene` into the emulator's
mods folder next to `ViceHook.dll`. Select Simplified Chinese in the generated settings or set `language=zh-CN` in
`Kerosene/settings.ini`, then open the menu and exercise the changed area.

## Review checklist

- The change modifies only intended locale values or the runtime lookup needed for new keys.
- All keys are valid UTF-8 and unique.
- Format placeholders match the English value.
- Hashes, model names, location IDs and search identifiers are unchanged.
- Uncertain proper nouns remain English rather than being guessed.
- `python tools/validate_locales.py` passes.
- The project builds successfully.

Generated binaries, release zips, personal game dumps and private translation research files should not be committed.

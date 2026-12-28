# Home Assistant card

A Lovelace card for a heater run by
[`esphome/espar-heater-cohabitation.yaml`](../esphome/espar-heater-cohabitation.yaml):
thermostat, run time, readings, the Pro's 3 timers (edit them here) and frost protection.
French, English and German, following your Home Assistant profile.

## Install

1. Copy `espar-heater-card.js` to `/config/www/`.
2. Settings → Dashboards → ⋮ → Resources → Add: URL `/local/espar-heater-card.js`, type
   *JavaScript module*.
3. Add a card (manual):

   ```yaml
   type: custom:espar-heater-card
   ```

## Options

| Option | Default | |
|---|---|---|
| `prefix` | found by itself | Entity ID prefix, e.g. `espar_heater` for `climate.espar_heater_heater`. Needed only with two heaters. |
| `title` | "Heater" (in your language) | |
| `language` | your profile's | `fr`, `en` or `de` |

The card expects the entity names of the example config. If you renamed an entity in
the YAML, its card section stays empty. Frost protection shows only with
`packages/frost-protection.yaml`.

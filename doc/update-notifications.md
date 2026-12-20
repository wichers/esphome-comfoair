# ComfoAir release notifications in Home Assistant

Use Home Assistant to compare the ComfoAir component already running on your
ESP with the latest release of [`wichers/esphome-comfoair`](https://github.com/wichers/esphome-comfoair/releases).
This only shows that an update is available. It cannot change your source ref,
build firmware, or flash a device. Your ESP does not need to contact GitHub.

## 1. Find the installed version

**On v1.2.0 or earlier?** These tags do not include the version sensor. Create
an [Input text helper](https://www.home-assistant.io/integrations/input_text/)
under **Settings → Devices & services → Helpers → Create helper → Text**.
Name it **ComfoAir installed version**, enter `1.2.0` if that is the version you
actually flashed, and use its entity ID (for example,
`input_text.comfoair_installed_version`) as `installed_entity` below. If unsure,
check `Component version` in the boot log. Update the helper only after flashing
and verifying a different version.

**On a future release or an explicitly chosen commit that includes
`component_version`?** Add this under your existing `comfoair:` in the ESPHome
YAML, then rebuild and flash manually:

```yaml
comfoair:
  # Keep your existing name, UART and entity options.
  component_version:
    name: ComfoAir Component Version
```

In Home Assistant, find that diagnostic text sensor on the ESPHome device and
use its actual entity ID as `installed_entity` below. It reports the ComfoAir
component version declared at compile time, not the ESPHome version, a Git
commit, or the ventilation unit's firmware version. An untagged build can
report `1.2.0` and still contain changes not in `v1.2.0`. Record the commit
separately when testing unreleased code.

## 2. Add the GitHub release sensor

Set up Home Assistant's [GitHub integration](https://www.home-assistant.io/integrations/github/)
and add `wichers/esphome-comfoair` as a repository to monitor. Find its
**Latest release** sensor and check that it has a `tag` attribute, for example
`v1.2.0`. Use its actual entity ID as `release_entity` below. The sensor state
is a release title, not a version; do not use **Latest tag** as the source.

## 3. Add a notification-only update entity

Paste this into Home Assistant's `configuration.yaml`, **not** the ESPHome
YAML. If you already have `template:`, add this list item under it rather than
adding a second `template:` key. Replace both example entity IDs.

```yaml
template:
  - variables:
      installed_entity: sensor.comfoair_component_version
      release_entity: sensor.wichers_esphome_comfoair_latest_release
      stable: '^(0|[1-9][0-9]*)[.](0|[1-9][0-9]*)[.](0|[1-9][0-9]*)$'
    update:
      - name: ComfoAir component update
        unique_id: comfoair_component_update
        availability: >-
          {% set installed = states(installed_entity) | trim | regex_replace('^v', '') %}
          {% set tag = state_attr(release_entity, 'tag') | default('', true) | trim | regex_replace('^v', '') %}
          {{ has_value(installed_entity) and has_value(release_entity)
             and installed is match(stable) and tag is match(stable) }}
        installed_version: >-
          {{ states(installed_entity) | trim | regex_replace('^v', '') }}
        latest_version: >-
          {% set installed = states(installed_entity) | trim | regex_replace('^v', '') %}
          {% set tag = state_attr(release_entity, 'tag') | default('', true) | trim | regex_replace('^v', '') %}
          {% if installed is match(stable) and tag is match(stable) %}
            {% set installed_parts = installed.split('.') | map('int') | list %}
            {% set latest_parts = tag.split('.') | map('int') | list %}
            {{ tag if latest_parts > installed_parts else installed }}
          {% else %}
            {{ none }}
          {% endif %}
        release_url: >-
          {{ state_attr(release_entity, 'url') or 'https://github.com/wichers/esphome-comfoair/releases/latest' }}
```

Check the configuration and reload **Template entities**. The update entity
is `on` for a newer stable release and `off` when there is no newer stable
release. Unknown or unavailable sources, an empty tag, and versions with a
prerelease suffix make the entity unavailable rather than showing an update.
A lower GitHub version is not offered as a downgrade. If you track multiple
ESP devices, create one update entity per device with a distinct `unique_id`.

To upgrade, read the release notes, change the ESPHome `source.ref` to the new
published tag, then rebuild and flash as usual. The YAML above has no `install`
action. See Home Assistant's [Template update documentation](https://www.home-assistant.io/integrations/template/#update)
for options. If your Home Assistant version does not support template update
entities, you can still watch **Releases** on the GitHub repository.

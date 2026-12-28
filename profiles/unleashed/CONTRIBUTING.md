# Contributing

Keep pull requests focused on one behavior or maintenance task. Start from the
latest `main`; use a local external-component source so tests exercise your
change. Include the problem, resulting behavior, and checks performed in the PR.

Install the pinned development tools in an isolated Python 3.12 environment:

```sh
python -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
.venv/bin/python -m unittest discover -s tests -v
.venv/bin/python -m pylint components tests .github/scripts
.venv/bin/python -m ruff check components tests .github/scripts
```

Run the tests before you open the pull request, and add one for what you changed. Format the C++ files
you touched with `.clang-format`. CI builds the firmware for all supported ESPHome versions and boards,
so you do not have to.

Never commit installation secrets or generated build files.

A new option also goes into one of the four levels in `examples/`: easy only shows, advanced
has what a user can do at the wall panel, installer what is behind the code of the installer,
developer everything else. Settings stay disabled in Home Assistant. If the option fits in none,
list it with the reason in `doc/entities.md` under "What no level contains".

To report another model, use the form
[Report your unit](https://github.com/Juxi98/comfoair-unleashed/issues/new?template=unit.yml).
Maintainers: add the messages of a report to `tests/recorder_test.h` as real recordings,
and do not describe made-up frames as recordings.

To report a bug, use the form
[Bug report](https://github.com/Juxi98/comfoair-unleashed/issues/new?template=bug.yml).

Maintainers: require passing ESPHome checks before merging.

## Publish a version

Use patch versions for fixes, minor versions for compatible additions, and major
versions when options or entities change in an incompatible way. Never move or overwrite
a published tag.

1. Update `VERSION`, `COMFOAIR_COMPONENT_VERSION` in `comfoair.h`, `README.md`, `CHANGELOG.md`
   and `RELEASE_NOTES.md`. The `ref` in the YAML of all pages must be the one in
   `check_release.py`. Run `python .github/scripts/check_release.py 1.0.0` with the actual version,
   it names the lines that are wrong.
2. Run the [tests](tests/README.md) and build the firmware.
3. Build and upload the commit with the YAML of a real installation. Check the board,
   the UART pins and the target before the upload. Compare the entities and readings
   with those before, and watch several polling cycles. Do not use installer or reset
   controls as a test.
4. Write into `RELEASE_NOTES.md` what was tested on hardware and what was not. Never
   mark a test as done that was not performed.
5. Push the commit to `main`. This publishes nothing yet.
6. Start **Actions > Release > Run workflow**. GitHub Actions run all checks and then create
   the tag and the GitHub Release. If the run fails, correct the cause and start it again.

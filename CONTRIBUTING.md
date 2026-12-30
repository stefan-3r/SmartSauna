# Contributing

🇩🇪 [Deutsche Version](CONTRIBUTING.de.md)

Pull requests are welcome. This is a spare-time project: **there is no support and no response time.** Issues and PRs may wait a long time or stay unanswered. Forks are welcome and encouraged (license: noncommercial).

Please also read the [Code of Conduct](CODE_OF_CONDUCT.md).

## Before you open a PR
- Open an issue first for anything larger than a fix.
- Build and test: `python3 -I firmware/scripts/fw.py test` (host tests, must stay green) and `python3 -I firmware/scripts/fw.py build --env d1mini32_display`. CI runs the tests on every PR.
- New protocol findings belong in `docs/de/protokoll.md` (with the evidence you have, e.g. a short decoded excerpt) before code changes.
- Keep PRs small, one topic each, no unrelated reformatting. Code comments are German, identifiers English/German as in the surrounding code.
- Anything touching the write path (`firmware/lib/sauna_griffin`, `platform/esp32/griffin_tx.*`) needs a test and an explanation of what can go wrong.

## Translations
A new language for display and web page is one file, `firmware/lang/<code>.txt`; no code changes are needed. Steps and rules (length limits, characters the display font can show): [firmware/lang/README.md](firmware/lang/README.md). Please look at the screens and say in the PR how you checked them.

A translated readme (`README.<code>.md` in the root folder, linked from the top of `README.md`) is welcome but optional. `README.md` stays authoritative; a translation that falls far behind may be removed. Safety texts (`SAFETY.md`) are only translated if the translator can vouch for the wording; otherwise link to the English version.

## Hardware testing
The maintainer has one installation (Harvia Combi with Griffin). PRs are tested in the host test suite and the simulator; changes that need the real heater are tested by the maintainer when time permits, or you test them and describe the result in the PR. Never test write-mode changes on a sauna that is not under your supervision.

## Sign-off (DCO)
Add `Signed-off-by: Your Name <mail>` to every commit (`git commit -s`). By doing so you confirm the [Developer Certificate of Origin](https://developercertificate.org/) and that your contribution may be distributed under this project's licenses (code: PolyForm Noncommercial 1.0.0; hardware/docs: CC BY-NC-SA 4.0).

## Reporting problems
Use the issue templates. Include firmware version, environment, a log excerpt and what you expected. Security problems: see SAFETY.md.

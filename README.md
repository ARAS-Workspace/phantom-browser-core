# ![Phantom Browser](chrome/app/theme/chromium/product_logo_64.png) Phantom Browser

Phantom Browser is a lightweight desktop browser built on Chromium. It leaves
out Google services and the browser-side surfaces it does not need, and keeps
the web platform that Chromium ships.

This repository is the Phantom Browser core: the Chromium source tree, imported
at 153.0.8010.12, with the Phantom Browser changes on the `phantom` branch. The
production package is built in the `phantom-browser` repository.

## Development

[phantom_tools/README.md](phantom_tools/README.md) describes the development
line: syncing the dependencies, building, the gn gates, the tests and the Linux
CI. [phantom_tools/IDE.md](phantom_tools/IDE.md) covers the IDE setup. Both
have a Turkish version next to them, and this file has one in
[README_TR.md](README_TR.md).

## Versions

`phantom/VERSION` holds the Phantom Browser version and `chrome/VERSION` the
Chromium version the tree is based on. The settings About page and
`chrome://version` show both. [Versioning](phantom_tools/README.md#versioning)
covers `phantom_tools/bump.sh`.

## License

Phantom Browser and the Chromium code it is built on are under the BSD 3-Clause
license in [LICENSE](LICENSE). LICENSE carries the copyright of The Chromium
Authors. The Phantom Browser changes are Copyright 2026 R. Emre ARAS, under the
same license.

The packages also carry two separate programs under the GNU General Public
License, version 3 or later: uBlock Origin, which is on, and NoScript, which is
off until the user turns it on. Their source, their licenses and the changes made
to them are in [third_party/ublock_origin](third_party/ublock_origin) and
[third_party/noscript](third_party/noscript).

Other third-party code is under its own license, found next to it under
`third_party/` and in the other directories that carry one. `chrome://credits`
lists them.

Chromium is a trademark of Google LLC. Phantom Browser is an independent
project, not affiliated with or endorsed by Google, the uBlock Origin project or
the NoScript project.

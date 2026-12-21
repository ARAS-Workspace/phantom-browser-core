<p align="center">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/phantom/chrome/app/theme/chromium/product_logo_128.png" width="112" alt="Phantom Browser icon">
</p>

<h1 align="center">Phantom Browser</h1>

<p align="center">
  <strong>English</strong> · <a href="README_TR.md" lang="tr">Türkçe</a>
</p>

<p align="center">
  A simple desktop browser for macOS and Linux, based on Chromium.<br>
  It comes with an ad blocker. You manage the device details that sites see.
</p>

<p align="center">
  <a href="https://github.com/ARAS-Workspace/phantom-browser-core/releases">Releases</a> ·
  <a href="#features">Features</a> ·
  <a href="#privacy">Privacy</a> ·
  <a href="#security">Security</a> ·
  <a href="#good-to-know">Good to Know</a> ·
  <a href="#installation">Installation</a>
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-site-info-en-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-site-info-en-light.webp" width="100%" alt="The dialog for what sites see, with values taken from a file and the changed groups of settings">
</picture>

## What is Phantom Browser?

Phantom Browser uses the web engine of Chromium. It works without a Google Account,
built-in AI tools or content suggestions. A new tab shows only the ghost icon.

## Features

- uBlock Origin blocks ads from the first start. You can turn on NoScript if you want it.
- You can edit the device and region details that sites can see, in 16 fields.
- You can manage the proxy settings directly in the browser.
- Third-party cookies are blocked by default. You can allow them for the sites you choose.
- Global Privacy Control (GPC) tells sites that you do not want your data sold or shared.
- The default search engine is DuckDuckGo. You can change it in the settings.
- The browser interface is available in 55 languages.

## Privacy

### What sites see

**Settings → Privacy and security → What sites see about this computer**

You can change details such as the time zone, the format of dates and numbers, the
keyboard layout, the processor, the memory, the screen and the graphics card. You can
export your settings to a file and use them on another computer of the same type.

For a field that you leave empty, sites see the real value.
**Location is the only exception.** Until you enter a location, even the sites that you
allow get no coordinates from the location API of the browser. The location that you
enter is not written to the exported file.

> These settings do not make you anonymous. Values that do not fit together can make
> your browser easier to tell apart. Sites can estimate your approximate location from
> your IP address.

### Proxy

**Settings → System → Proxy**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-proxy-en-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-proxy-en-light.webp" width="100%" alt="The manual proxy configuration with a SOCKS5 server and the fields for the username and the password">
</picture>

You can connect directly, use the system settings or auto-detection, enter a PAC
address, or set up the proxy manually.

- HTTP, HTTPS, SOCKS4 and SOCKS5 are supported.
- You can connect to SOCKS5 servers that ask for a username and a password.
- You can set the addresses that are reached without the proxy, and choose whether WebRTC uses it.

### Background connections

Phantom Browser has a reduced scope of telemetry. Usage surveys and the automatic upload
of crash reports are removed. What you type in the address bar is not sent to the search
engine until you submit the search.

Two components that are used to verify certificates are updated by the component updater
of Chromium itself. In a network log of a new profile with no site open, connections to
two Google addresses were seen for this.

| Address                 | Purpose                                     |
|-------------------------|---------------------------------------------|
| `update.googleapis.com` | To check for new versions of the components |
| `edgedl.me.gvt1.com`    | To download the current components          |

## Extensions

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-extensions-en-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-extensions-en-light.webp" width="100%" alt="The extensions page with uBlock Origin on and NoScript off">
</picture>

| Extension     | At first start | How is it managed?                                                          |
|---------------|----------------|-----------------------------------------------------------------------------|
| uBlock Origin | On             | You update the filter lists by hand from the dashboard of the extension.    |
| NoScript      | Off            | The list of trusted sites is empty. You choose which sites can run scripts. |

You can turn both extensions on and off on the **Extensions** page.

## Security

Phantom Browser 0.2.0 is based on Chromium 153.0.8010.55. I brought the security fixes of
newer Chrome releases to this base.

I went through the 1,881 CVE entries in the release notes from Chrome 154 to Chrome 159
one by one. Of the vulnerabilities reported in them, 1,472 are fixed in the source code of
Phantom. 404 do not affect Phantom. For three entries, the Chromium team published
documentation only.

I want to point out two entries. I could not find the fixes for
[CVE-2026-102322](https://chromereleases.googleblog.com/2026/10/stable-channel-update-for-desktop_086471744.html)
and [CVE-2026-121112](https://chromereleases.googleblog.com/2026/11/stable-channel-update-for-desktop.html)
in the public change history of Chromium.
Do not count these two vulnerabilities as fixed in 0.2.0.

The components that are most exposed to attacks are newer than their counterparts in
Chromium 153. Phantom uses version 16.0.141.13 of the V8 JavaScript engine. I moved the
graphics, video call and PDF libraries to the versions that Chromium 160 uses. The macOS
packages are signed and go through the notarization process of Apple.

### References

**Security fixes**

- Security fixes from Chrome 154, 155 and 156 — [fc19ae67bc](https://github.com/ARAS-Workspace/phantom-browser-core/commit/fc19ae67bc)
- 49 further fixes and the adaptations left from the earlier work — [d1756ea27f](https://github.com/ARAS-Workspace/phantom-browser-core/commit/d1756ea27f)
- Fixes taken from the Chromium main branch up to version 159.0.8154.59 — [e1bb114c77](https://github.com/ARAS-Workspace/phantom-browser-core/commit/e1bb114c77)
- Seven fixes for WebRTC, WebGPU and the Sanitizer — [6bfef3da9e](https://github.com/ARAS-Workspace/phantom-browser-core/commit/6bfef3da9e)
- The MIME handler API turned off by default, to prevent third-party extensions from taking over file types — [768a26f44c](https://github.com/ARAS-Workspace/phantom-browser-core/commit/768a26f44c)

**Updated components**

- V8 moved to version 16.0.141.13 — [1731d6b595](https://github.com/ARAS-Workspace/phantom-browser-core/commit/1731d6b595)
- ANGLE, Dawn, WebRTC and PDFium moved to the versions that Chromium 160 uses — [e360927d49](https://github.com/ARAS-Workspace/phantom-browser-core/commit/e360927d49)
- Skia moved to the version that Chromium 160 uses — [cba5fe3ab7](https://github.com/ARAS-Workspace/phantom-browser-core/commit/cba5fe3ab7)
- Media, text and storage libraries updated — [13933e178e](https://github.com/ARAS-Workspace/phantom-browser-core/commit/13933e178e)

I took the following three components from my own forks, where I applied the security fixes.

- DevTools — [397e262b82](https://github.com/ARAS-Workspace/phantom-browser-core/commit/397e262b82)
- fontconfig — [11287ce9bf](https://github.com/ARAS-Workspace/phantom-browser-core/commit/11287ce9bf)
- BoringSSL — [0ad6f05894](https://github.com/ARAS-Workspace/phantom-browser-core/commit/0ad6f05894)

**Default privacy settings**

- Third-party cookies blocked by default — [753860a02b](https://github.com/ARAS-Workspace/phantom-browser-core/commit/753860a02b)
- Global Privacy Control turned on, and the defaults of four privacy settings changed — [796c7da1a5](https://github.com/ARAS-Workspace/phantom-browser-core/commit/796c7da1a5)
- Ad APIs turned off — [3c6e7f2072](https://github.com/ARAS-Workspace/phantom-browser-core/commit/3c6e7f2072)
- Search suggestions in the address bar turned off — [a7fd23b06f](https://github.com/ARAS-Workspace/phantom-browser-core/commit/a7fd23b06f)

## Good to know

- **The browser does not update itself.** You need to download and install new versions from the [Releases](https://github.com/ARAS-Workspace/phantom-browser-core/releases) page.
- **There is no Google Safe Browsing.** The phishing and malware warnings of that service are not shown.
- **Passwords, addresses and card details** are not stored for filling in web forms. You can use a separate password manager.
- **Passkeys** work over a wired connection only. You cannot sign in with a QR code or over a wireless connection.
- **There is no account sync.** Your bookmarks and history stay on this computer.
- **H.264, AAC and DRM are not supported.** Streams that require them do not play.
- **You cannot install extensions from the Chrome Web Store.** In Developer mode, you can load an unpacked extension from a folder.
- **Installing PWAs and push notifications** are not supported. You cannot install sites as apps.
- **Bluetooth, USB and HID:** sites have no access to device interfaces like these. Camera and microphone permissions are managed separately.

## Installation

From the [Releases](https://github.com/ARAS-Workspace/phantom-browser-core/releases)
page, download the package for your system and the `SHA256SUMS` file of the same
release to the same folder.

| System                    | Processor     | End of the package name |
|---------------------------|---------------|-------------------------|
| macOS 13 or later         | Apple silicon | `-mac-arm64.dmg`        |
| macOS 13 or later         | Intel         | `-mac-x64.dmg`          |
| Debian or Ubuntu          | x86-64        | `-linux-x64.deb`        |
| Debian or Ubuntu          | ARM64         | `-linux-arm64.deb`      |
| Other Linux distributions | x86-64        | `-linux-x64.tar.xz`     |
| Other Linux distributions | ARM64         | `-linux-arm64.tar.xz`   |

### Verify the file

In a terminal, go to the folder with the downloaded files and run the command for your system.

**macOS**

```bash
shasum -a 256 --ignore-missing -c SHA256SUMS
```

**Linux**

```bash
sha256sum --ignore-missing -c SHA256SUMS
```

Do not go on with the installation until you see `OK` next to the full name of the package that you downloaded.

### macOS

Open the `.dmg` file and drag Phantom Browser to the Applications folder.

### Debian and Ubuntu

Use the name of the file that you downloaded. The example below is for the x86-64 package of version 0.2.0.

```bash
sudo apt install ./PhantomBrowser-0.2.0-linux-x64.deb
```

The package adds no APT repository to your system.

### Other Linux distributions

Unpack the archive in any folder and run the `phantom-browser` file in it.
It needs no administrator rights. The example below is for the x86-64 package of version 0.2.0.

```bash
tar -xf PhantomBrowser-0.2.0-linux-x64.tar.xz
./PhantomBrowser-0.2.0-linux-x64/phantom-browser
```

Your distribution needs to allow user namespaces.
On Debian and Ubuntu, use the `.deb` package.

## Updates

| What is updated?                                                                                                                           | How is it updated?                                                             |
|--------------------------------------------------------------------------------------------------------------------------------------------|--------------------------------------------------------------------------------|
| Phantom Browser                                                                                                                            | You download and install the new version by hand.                              |
| [CRLSet](https://www.chromium.org/Home/chromium-security/crlsets/)                                                                         | Chromium updates the list of certificates to block in the background.          |
| [PKI Metadata](https://chromium.googlesource.com/chromium/src/+/main/chrome/browser/component_updater/pki_metadata_component_installer.cc) | Chromium updates the trust data used to verify certificates in the background. |
| uBlock Origin filters                                                                                                                      | You update them by hand from the dashboard of the extension.                   |

Type `phantom://components` in the address bar to see the versions of **CRLSet** and
**PKI Metadata**, and to check each of them for updates.
An update of these two components does not change the version of the browser.

## Development

- [Building and Testing](phantom_tools/README.md)
- [IDE Setup](phantom_tools/IDE.md)
- [Version Management](phantom_tools/README.md#versioning)

For questions, suggestions and bug reports, you can
[open an issue on GitHub](https://github.com/ARAS-Workspace/phantom-browser-core/issues).

## License

The source code of Phantom Browser and Chromium is under the [BSD 3-Clause](LICENSE) license.
The copyright of Chromium belongs to The Chromium Authors.

Phantom Browser changes © 2026 R. Emre ARAS.

[uBlock Origin](third_party/ublock_origin) and [NoScript](third_party/noscript), which come
with the package, are distributed under version 3 or later of the GNU General Public
License (GPL). You can see the licenses of the other third-party components on the
`phantom://credits` page.

Chromium is a trademark of Google LLC. Phantom Browser is an independent project. It has
no official connection with Google, uBlock Origin or NoScript.

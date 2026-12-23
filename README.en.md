# MAS

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/logo-light-ink.svg">
  <img src="images/logo-dark-ink.svg" alt="MAS" width="300">
</picture>

[العربية](README.md)

An interactive notch for Windows 11, with a tasks, projects and habits app and desktop widgets. All three share the same data, which stays on your PC with no account. You can also share a project with other people through an invite link.

> **Early version.** It has been tested on very few machines, mostly on one. Expect rough edges. Reports help.

**[⬇ Download MAS 2.0](https://github.com/QASWAR-S2/MAS/raw/main/download/MAS-Setup.exe)**

![Today page](images/home-en.png)

## Install

You need Windows 11, 64-bit. Windows 10 is untested.

1. [Download `MAS-Setup.exe`](https://github.com/QASWAR-S2/MAS/raw/main/download/MAS-Setup.exe). If the browser says the file is not commonly downloaded, choose Keep.
2. Run it. Windows will say "Windows protected your PC". Choose **More info**, then **Run anyway**.
3. Click Install (the button says «تنصيب», the installer is in Arabic). It installs for your account only and needs no administrator rights.

The warning appears because MAS has no paid code signature, so Windows does not know the publisher. Download it only from this page. To check the file, compare `Get-FileHash .\MAS-Setup.exe` with [`SHA256SUMS.txt`](download/SHA256SUMS.txt).

The first start walks you through language, your name and picture, city, notch style, starting with Windows, app notifications and iPhone. Only the name is required.

![Welcome](images/welcome-en.png)

## What it does

- **Notch:** clock, battery and network, today's tasks, focus timer, media and volume, prayer times and dhikr, downloads, and a shelf for files and copied pictures.
- **Notifications and calls** from PC apps and from an iPhone.
- **App:** tasks, projects with milestones, a goal map, habits, pages, a Hijri and Gregorian calendar, focus sessions, rounds with breaks between them, and statistics.
- **Themes:** navy, black, ivory and ice, plus dark and light. The icon follows the theme.
- **Widgets:** 11 desktop widgets. You can type straight into notes, tasks and the countdown.

![The four themes](images/themes.png)
![Notch](images/notch-events.png)
![Widgets](images/widgets.png)

## Shared projects

Open a project, press Share, and send the invite link. It works for one person, expires after 24 hours, and nobody joins without your approval. Both sides see the same number, so you know who it is.

People can be manager, deputy or member, and the manager decides who may assign tasks. An assigned task stays pending until its owner accepts or declines it. Only the project, its tasks and the pages you pick are shared. Every PC keeps a full copy and works offline.

Sharing goes through an encrypted mailbox on Cloudflare. Content is encrypted on your PC first, and the key never reaches the mailbox. The feature is new and has only been tried in a test environment so far.

## iPhone

Notifications and calls come over Bluetooth, with no app on the phone.

1. In MAS: Settings, Notch, iPhone, then "Link iPhone".
2. On the iPhone: open Settings, then Bluetooth, keep that screen open, tap the PC's name and accept the code on both devices.
3. Tap (i) next to the PC and turn on **Share System Notifications**.

You can answer or decline a call from the notch, but the sound stays on the phone. You cannot reply to messages. Do not run Phone Link at the same time.

## PC app notifications

Off until you turn it on. Windows lets only an app with a signed identity read notifications. Turning it on adds a certificate named `MAS Notch` to your Trusted People store (Windows asks first) and registers a small identity file, `MAS.msix`. Its private key was destroyed after signing, so it cannot sign anything else. Turning the feature off, or uninstalling MAS, removes it.

## Privacy

- Everything is stored in `%LOCALAPPDATA%\MAS`. There is no account.
- Notifications are shown, not stored and not sent.
- **MAS sends only two things, both by your choice:**
  - A project you share, encrypted, with the name and picture its members see. If you share nothing, nothing is sent.
  - An iPhone app's identifier (such as `com.example.app`) to Apple's App Store, once per app, to download its icon. This happens only if you link an iPhone. Turn it off with "App icons from the App Store".
- App usage tracking, clipboard history and starting with Windows are off until you turn them on.

[What each file holds](docs/privacy.md) (Arabic)

## Update and uninstall

Run a newer installer over the old version to update. Your data stays. There are no automatic updates. Uninstall from Windows Settings, Apps. Your data is kept: delete `%LOCALAPPDATA%\MAS` if you do not want it.

## Known limits

Prayer times cover 150 Saudi cities and governorates, in Saudi time. Phone notifications work with iPhone only. Shared projects have no comments or file upload, and one person cannot sync two PCs. Most Bluetooth adapters and screen setups are untested.

## Report a problem

[Open an issue](https://github.com/QASWAR-S2/MAS/issues/new/choose). `crash.txt`, `start-log.txt`, `phone-log.txt` and `notify-log.txt` in `%LOCALAPPDATA%\MAS` help. They hold times, app names or identifiers and text lengths, never the text itself. Issues are public, so read a file before attaching it, and **do not attach `data.json` or `sync.bin`**: they hold your tasks and pages, and your sharing keys.

## Source and licences

The source code is not published. Third-party parts and their licences are in [THIRD-PARTY.md](THIRD-PARTY.md). MAS is not affiliated with Apple or Microsoft.

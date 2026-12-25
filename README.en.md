# MAS

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/logo-light-ink.svg">
  <img src="images/logo-dark-ink.svg" alt="MAS" width="300">
</picture>

[العربية](README.md)

An interactive notch for Windows 11, with a tasks, projects and habits app and desktop widgets. All three share the same data, which stays on your PC with no account. You can also share a project with other people through an invite link.

> **Early version.** It has been tested on very few machines, mostly on one. Expect rough edges. Reports help.

**[⬇ Download MAS 2.1](https://github.com/QASWAR-S2/MAS/raw/main/download/MAS-Setup.exe)**

![Today page](images/home-en.png)

**New in 2.1:** task states, focusing on one task, Google Calendar, quotes during focus, and files and hand-ins in projects.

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
- **Task states:** to do, in progress, on hold, done or cancelled, changed with one press. Your day is ordered: due now, in progress, today, then what is left over from before.
- **Focus on a task:** open-ended, 25, 45 or 60 minutes, your own length, or rounds. Sessions and totals are kept inside the task, and when you stop, the notch asks whether you finished it.
- **Quotes:** 236 Arabic verses, hadiths and sayings from classical books, shown silently in the notch while you focus. Off by default when MAS is in English.
- **Google Calendar:** paste your calendar's secret iCal link to see its events in Today, the calendar and the widgets, with a notch alert before each one. MAS only reads, it never changes your calendar.
- **App:** tasks, projects with milestones, a goal map, habits, pages, a Hijri and Gregorian calendar, focus sessions, rounds with breaks between them, and statistics.
- **Themes:** navy, black, ivory and ice, plus dark and light. The icon follows the theme.
- **Widgets:** 12 desktop widgets. You can type straight into notes, tasks and the countdown.

![Task states](images/tasks-en.png)
![Focus on a task](images/task-focus-en.png)
![Google Calendar events](images/google-calendar-en.png)
![Where your focus went](images/analytics-en.png)
![The four themes](images/themes.png)
![Task reminder, a verse during focus, the question after a session, and an event alert](images/notch-tasks.png)
![Message, call and dhikr in the notch](images/notch-events.png)
![Widgets](images/widgets.png)

## Shared projects

Open a project, press Share, and send the invite link. It works for one person, expires after 24 hours, and nobody joins without your approval. Both sides see the same number, so you know who it is.

![A shared project](images/project-en.png)

People can be manager, deputy or member, and the manager decides who may assign tasks. An assigned task stays pending until its owner accepts or declines it. Only the project, its tasks and the pages you pick are shared. Every PC keeps a full copy and works offline.

You can see the state of every task, who is working on it and since when. Focus minutes are never shown to others. Members propose tasks and a manager or deputy approves them, unless you open adding to everyone. Tasks can carry files and links, and a task can require a file with its hand-in, which is then approved or sent back. Files up to 25 MB reach the members encrypted. Larger ones stay on your PC, so share a link instead.

Sharing goes through an encrypted mailbox on Cloudflare. Content is encrypted on your PC first, and the key never reaches the mailbox. The feature has only been tried in a test environment so far. **Every member must update to 2.1.**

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
- **MAS goes online for only three things, all by your choice:**
  - A project you share and its task files, encrypted, with the name and picture its members see. If you share nothing, nothing is sent.
  - An iPhone app's identifier (such as `com.example.app`) to Apple's App Store, once per app, to download its icon. This happens only if you link an iPhone. Turn it off with "App icons from the App Store".
  - Your Google Calendar link, if you add one. Your PC reads the events straight from Google.
- App usage tracking, clipboard history and starting with Windows are off until you turn them on.

[What each file holds](docs/privacy.md) (Arabic)

## Update and uninstall

Run a newer installer over the old version to update. Your data stays. There are no automatic updates. Uninstall from Windows Settings, Apps. Your data is kept: delete `%LOCALAPPDATA%\MAS` if you do not want it.

## Known limits

Prayer times cover 150 Saudi cities and governorates, in Saudi time. Phone notifications work with iPhone only. Shared projects have no comments, and one person cannot sync two PCs. Google Calendar is read-only and refreshes every 15 minutes. Most Bluetooth adapters and screen setups are untested.

## Report a problem

[Open an issue](https://github.com/QASWAR-S2/MAS/issues/new/choose). `crash.txt`, `start-log.txt`, `phone-log.txt` and `notify-log.txt` in `%LOCALAPPDATA%\MAS` help. They hold times, app names or identifiers and text lengths, never the text itself. Issues are public, so read a file before attaching it, and **do not attach `data.json`, `sync.bin` or `cal.bin`**: they hold your tasks and pages, your sharing keys and your calendar link.

## Source and licences

The source code is not published. Third-party parts and their licences are in [THIRD-PARTY.md](THIRD-PARTY.md). MAS is not affiliated with Apple or Microsoft.

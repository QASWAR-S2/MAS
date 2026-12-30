<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/logo-light-ink.svg">
  <img src="images/logo-dark-ink.svg" alt="MAS" width="280">
</picture>

### An interactive notch for Windows 11, with your whole day in it

Tasks, events, timetable, projects and habits, on your PC and your phone.<br>
And an assistant that knows them, on your own account.

[![Version](https://img.shields.io/github/v/release/QASWAR-S2/MAS?label=MAS&color=2a63cf)](https://github.com/QASWAR-S2/MAS/releases/latest) [![Licence](https://img.shields.io/badge/GPL--3.0-2a63cf)](LICENSE) ![Windows 11](https://img.shields.io/badge/Windows-11-2a63cf)

**[⬇ Download MAS for Windows](https://github.com/QASWAR-S2/MAS/releases/latest/download/MAS-Setup.exe)** &nbsp;·&nbsp; **[📱 Open it on your phone](https://masapp.online/app/)** &nbsp;·&nbsp; [العربية](README.md)

</div>

![The Today page in MAS](images/home-en.png)

Free, open source, no account, and your data stays on your devices. In Arabic and English.

> **MAS is new.** It has been tried on only a few devices. Expect rough edges, and please report them.

## New in 3.0

- **Ask MAS:** an assistant inside MAS, with your ChatGPT account or a Claude key.
- **It makes files:** PDF, Word, Excel and PowerPoint. It also reads the pictures and files you attach.
- **From anywhere:** the notch, the Today page, and a desktop widget.
- **MAS inside ChatGPT and Claude:** write "add an appointment" there and it shows up in MAS.
- **The source code is open.**

[All changes](CHANGELOG.md) (Arabic). On 2.2 already? The update comes to you inside MAS.

## Ask MAS

Ask "what do I have tomorrow?", or paste meeting notes and say "get the tasks out of this". It adds them to MAS, and every change it makes is shown with an **Undo**.

![A chat with MAS that turned meeting notes into tasks](images/assistant-en.png)

**Files** (on the PC): attach a picture, a PDF or an Office file and it reads it. Ask for a file and it makes one.

![Files made by MAS](images/assistant-files.png)

**From the notch:** ask while you are in any program. Drop a file on it, or press `Ctrl + Alt + S` to cut out a part of the screen and ask about it.

<img src="images/assistant-notch.png" alt="Asking from the notch" width="620">

**Turning it on:** it is off until you link it in Settings, Assistant. Choose one:

| | What you need | Where it works | Cost |
|---|---|---|---|
| **ChatGPT** | Sign in with your account | PC | Counts against your ChatGPT plan |
| **Claude** | An API key from Anthropic | PC and phone | You pay Anthropic for what you use |

MAS takes nothing. It cannot draw pictures.

**The other way round:** link MAS to ChatGPT or Claude themselves, and ask there "what do I have today", even with your PC off. In MAS open Settings, Assistant, copy the address of MAS, and add it in ChatGPT (Plugins, add an MCP server) or Claude (Settings, Connectors, add a custom connector). MAS then shows a code and asks for your approval.

## What else is in it

**The notch** sits at the top of the screen with the time, battery, tasks, focus timer, volume and media, prayer times, downloads, and a shelf for files and copied pictures. Notifications from PC apps appear there, and so do an iPhone's notifications and calls, over Bluetooth.

<img src="images/notch-open.png" alt="The notch, open" width="560">

<img src="images/notch-events.png" alt="Message, call and dhikr in the notch" width="560">

**Your day:** type "dentist tomorrow 4pm" or "hand in the paper January 15", and you see the day it understood before you press Enter. Tasks have states, and the calendar brings together your events, lectures, holidays and Google Calendar. You are reminded ahead of time, and again at the start.

![Task states](images/tasks-en.png)
![Calendar with lectures, an event and a holiday](images/calendar-en.png)

**Focus:** start a timer on a task, open-ended, for a set time, or in rounds, and see later where your time went.

![Where your focus went](images/analytics-en.png)

**Projects:** milestones, progress and a goal map. Share a project with a link, hand out tasks, attach files, and approve the work or send it back. Nobody joins without your approval, and the content is encrypted on your device before it leaves.

![A shared project](images/project-en.png)

**Widgets:** 13 for the desktop, in colours you choose. You can type straight into them.

![Widgets](images/widgets.png)

**Themes:** navy, black, ivory and ice.

![The four themes](images/themes.png)

## On your phone

It opens in the browser at **[masapp.online/app](https://masapp.online/app/)** and becomes an icon on your screen like any app. No app store, no PC needed, and it works offline.

![Today, the calendar and quick add on the phone](images/phone-en.png)

- **iPhone:** in Safari tap Share, then "Add to Home Screen", **and start from the icon, not in Safari**. Notifications need iOS 16.4 or later.
- **Android:** in Chrome, install it from MAS or from the browser menu.

**Sync with the PC:** Settings, Sync shows a code to scan with the phone. No account, encrypted, up to 10 devices.

> **Keep your recovery code.** If you lose every device and the code, your data is gone and nobody can bring it back, because only you hold the key.

## Install

You need 64-bit Windows 11.

1. [Download `MAS-Setup.exe`](https://github.com/QASWAR-S2/MAS/releases/latest/download/MAS-Setup.exe). If the browser says the file is not commonly downloaded, choose Keep.
2. Run it. If Windows says "Windows protected your PC", press **More info**, then **Run anyway**. It warns because MAS has no paid code-signing certificate. Download it from this page only, and compare its hash with [`SHA256SUMS.txt`](download/SHA256SUMS.txt) if you like.
3. Press Install. It installs for your account only and never asks for administrator rights.

**Updates:** from 2.2 on, the notch tells you when a new version is out, and nothing is downloaded or installed until you press. From 2.0 or 2.1, run the new installer over the old version. Your data stays.

**Uninstall:** stop syncing first if you use it, then remove MAS from Windows Settings, Apps. Your data stays in `%LOCALAPPDATA%\MAS` until you delete that folder.

## Privacy

- **Your data stays on your devices.** No account, no ads, no usage statistics.
- **Sync and sharing are encrypted.** The MAS server passes the data on and cannot open it.
- **The assistant is off until you link it.** Your question goes straight from your device to OpenAI or Anthropic, with what it needs from your data and the files you attach. It does not pass through the MAS server.
- **One exception to know about:** if you link MAS inside ChatGPT or Claude, the MAS server opens your data for the moment of each request in order to answer it, and stores nothing opened. If you do not link it, this never happens.
- App tracking, clipboard history and starting with Windows are off until you turn them on. App usage never leaves your PC.

[Every file MAS keeps, and when it goes online](docs/privacy.md) (Arabic)

## Known limits

- Prayer times cover 150 Saudi cities and governorates only.
- The assistant makes mistakes. Check what it adds, and read its files before you send them.
- Linking MAS inside ChatGPT and Claude is new and hardly tried.
- MAS on the phone was tried on two devices. It has no widgets and no Dynamic Island, and its assistant works with a Claude key only and without files.
- Google Calendar is read-only and refreshes every 15 minutes.
- Only an iPhone can show its notifications in the notch.
- Windows 10 was not tried.

## Report a problem

[Open an issue](https://github.com/QASWAR-S2/MAS/issues/new/choose). `crash.txt`, `start-log.txt`, `phone-log.txt` and `notify-log.txt` in `%LOCALAPPDATA%\MAS` help. They hold times, app names and text lengths, never the text itself. Issues are public, so read a file before attaching it.

**Do not attach** `data.json`, `before-sync.json` or files like them, `backups`, `sync.bin`, `cal.bin`, `ai.bin` or `ai-chats`: they hold your tasks, pages, chats and keys. Never post a picture of a link code or a recovery code.

## Source code

| Folder | What is in it |
|---|---|
| [`app/`](app) | The Windows program: notch and widgets (C++), and the interface (JavaScript) |
| [`phone/`](phone) | MAS on the phone |

[How to build it](BUILDING.md). The licence is [GPL-3.0](LICENSE): use it, change it and share it, as long as it stays open under the same licence. The sync server is not included.

**The name, logo, icons and films are not covered by the licence.** If you publish your own version, give it another name. [Details](TRADEMARK.md)

For now we take reports and ideas, [but no code](CONTRIBUTING.md). Third-party parts are in [THIRD-PARTY.md](THIRD-PARTY.md).

MAS is not affiliated with Apple, Microsoft, OpenAI or Anthropic.

# MAS

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/logo-light-ink.svg">
  <img src="images/logo-dark-ink.svg" alt="MAS" width="300">
</picture>

[العربية](README.md)

An interactive notch for Windows 11, with an app for tasks, events, a class timetable, projects and habits, and desktop widgets. The same app runs on your phone. There is no account, and your data lives on your own devices. You can also share a project with other people through an invite link.

> **Early version.** It has been tried on very few devices: mostly one PC, one iPhone and one Android phone. Expect rough edges. Reports help.

**[⬇ Download MAS 2.2 for Windows](https://github.com/QASWAR-S2/MAS/releases/latest/download/MAS-Setup.exe)** &nbsp;&nbsp;&nbsp; **[📱 Open it on your phone](https://masapp.online/app/)**

<a href="https://masapp.online/app/"><img src="images/qr-app.png" alt="A code that opens MAS on your phone" width="132"></a>

Point your phone's camera at the code to open MAS. [How to set it up](#mas-on-your-phone)

![Today page](images/home-en.png)

**New in 2.2:** MAS on your phone, sync between your devices, your own events, a class timetable with holidays, Gregorian and Hijri dates in quick add, and updates from inside MAS.

**On 2.0 or 2.1?** Download 2.2 by hand this once and run it over the old version. Your data stays, and later versions come from inside MAS.

## Install

You need Windows 11, 64-bit. Windows 10 is untested.

1. [Download `MAS-Setup.exe`](https://github.com/QASWAR-S2/MAS/releases/latest/download/MAS-Setup.exe). If the browser says the file is not commonly downloaded, choose Keep.
2. Run it. Windows will say "Windows protected your PC". Choose **More info**, then **Run anyway**.
3. Click Install (the button says «تنصيب», the installer is in Arabic). It installs for your account only and needs no administrator rights.

The warning appears because MAS has no paid code signature, so Windows does not know the publisher. Download it only from this page. To check the file, compare `Get-FileHash .\MAS-Setup.exe` with [`SHA256SUMS.txt`](download/SHA256SUMS.txt).

The first start walks you through language, your name and picture, city, notch style, starting with Windows, app notifications and iPhone. Only the name is required.

![Welcome](images/welcome-en.png)

## What it does

- **Notch:** clock, battery and network, today's tasks, focus timer, media and volume, prayer times and dhikr, downloads, and a shelf for files and copied pictures.
- **Notifications and calls** from PC apps and from an iPhone.
- **Events:** one day or several, timed or all day, with a place, colour and note, repeating daily, weekly or monthly. They appear beside your tasks in Today, the calendar, the widgets and the notch.
- **Class timetable:** term dates, subjects with their days, times and rooms, and holidays that hide the lectures.
- **Quick add** understands dates such as `Dentist January 15 at 4`, and Hijri ones too. It shows the day it understood before you press Enter.
- **Reminders** come twice, ahead of time and at the start. Lectures only ahead.
- **Task states:** to do, in progress, on hold, done or cancelled, changed with one press. Your day is ordered: due now, in progress, today, then what is left over from before.
- **Focus on a task:** open-ended, 25, 45 or 60 minutes, your own length, or rounds. Sessions and totals are kept inside the task, and when you stop, the notch asks whether you finished it.
- **Quotes:** 236 Arabic verses, hadiths and sayings from classical books, shown silently in the notch while you focus. Off by default when MAS is in English.
- **Google Calendar:** paste your calendar's secret iCal link to see its events beside your own in Today, the calendar and the widgets, with notch alerts. MAS only reads, it never changes your calendar.
- **App:** tasks, projects with milestones, a goal map, habits, pages, a Hijri and Gregorian calendar, focus sessions, rounds with breaks between them, and statistics.
- **Themes:** navy, black, ivory and ice, plus dark and light. The icon follows the theme.
- **Widgets:** 12 desktop widgets. You can type straight into notes, tasks and the countdown.

![The calendar with lectures, an event and a holiday](images/calendar-en.png)
![The class timetable](images/timetable-en.png)
![Notch reminders: an event, a lecture, and a task with its buttons](images/notch-reminders.png)
![Task states](images/tasks-en.png)
![Focus on a task](images/task-focus-en.png)
![Google Calendar events](images/google-calendar-en.png)
![Where your focus went](images/analytics-en.png)
![The four themes](images/themes.png)
![Task reminder, a verse during focus, the question after a session, and an event alert](images/notch-tasks.png)
![Message, call and dhikr in the notch](images/notch-events.png)
![Widgets](images/widgets.png)

## MAS on your phone

It opens in the browser at **[masapp.online/app](https://masapp.online/app/)** and becomes an icon on your screen like any app. No app store, and no PC needed.

![Today, the calendar and quick add on the phone](images/phone-en.png)

**iPhone** (notifications need iOS 16.4 or later):

1. Open the link in **Safari** and pick an icon colour.
2. Tap Share, then "Add to Home Screen".
3. Close Safari, open MAS **from the icon** and start there. The iPhone keeps Safari's data apart from the icon's, so what you write in Safari will not be in the app.

**Android:** open the link in **Chrome** and install it from MAS itself or from the browser menu.

The first screen offers "Start on the phone" if you are new, or "I have MAS on a PC" to link it.

![Adding MAS to the Home Screen, the first screen, and notifications](images/phone-start-en.png)

- **Works offline** after the first opening, and syncs when the connection is back.
- **Notifications:** you turn them on in More, Settings, Notifications. They cover tasks, events, lectures, habits and shared projects, with MAS closed.
- **Sharing:** create a project, invite people, approve them and hand out tasks from the phone. The people you invite can join from theirs.

![An invite from the phone, the same number on both sides, and the project after joining](images/phone-sharing-en.png)

**Files:** attach photos and files to your tasks from the phone, up to 25 MB each. Pictures, video, audio and text open inside MAS, and on Windows PDF does too. A file someone else sent is downloaded when you press it.

## Sync between your devices

The same tasks, events, timetable and projects on your phone and PCs, up to 10 devices, with no account. On a PC it is off until you link a device.

1. On the PC: Settings, Sync, then "Link a phone or PC". A code appears.
2. On the phone: open MAS, choose "I have MAS on a PC" and scan the code.
3. Both show the same number. Check it and approve.

![Linking a device. This code is only an example](images/sync-en.png)

The code works for one device and expires after 10 minutes. Linking deletes nothing: what is on both sides is put together, and a copy is kept from before.

**Keep your recovery code.** You create it in the same place and keep it somewhere else. If you lose every device and the code, **your data is gone and nobody can bring it back**, because it is encrypted and only you hold the key.

## Shared projects

Open a project, press Share, and send the invite link. It works for one person, expires after 24 hours, and nobody joins without your approval. Both sides see the same number, so you know who it is.

![A shared project](images/project-en.png)

People can be manager, deputy or member, and the manager decides who may assign tasks. An assigned task stays pending until its owner accepts or declines it. Only the project, its tasks and the pages you pick are shared. Every PC keeps a full copy and works offline.

You can see the state of every task, who is working on it and since when. Focus minutes are never shown to others. Members propose tasks and a manager or deputy approves them, unless you open adding to everyone. Tasks can carry files and links, and a task can require a file with its hand-in, which is then approved or sent back. Files up to 25 MB reach the members encrypted. Larger ones stay on your PC, so share a link instead.

Sharing goes through an encrypted mailbox on Cloudflare. Content is encrypted on your PC first, and the key never reaches the mailbox. Sharing works from the phone too. It has hardly been tried between real devices yet, **and it is best if every member updates to 2.2.**

## iPhone notifications in the notch

This is separate from MAS on your phone: the iPhone's notifications and calls come to the notch over Bluetooth, with nothing to install on the phone. You can use either one, or both.

1. In MAS: Settings, Notch, iPhone, then "Link iPhone".
2. On the iPhone: open Settings, then Bluetooth, keep that screen open, tap the PC's name and accept the code on both devices.
3. Tap (i) next to the PC and turn on **Share System Notifications**.

You can answer or decline a call from the notch, but the sound stays on the phone. You cannot reply to messages. Do not run Phone Link at the same time.

## PC app notifications

Off until you turn it on. Windows lets only an app with a signed identity read notifications. Turning it on adds a certificate named `MAS Notch` to your Trusted People store (Windows asks first) and registers a small identity file, `MAS.msix`. Its private key was destroyed after signing, so it cannot sign anything else. Turning the feature off, or uninstalling MAS, removes it.

## Privacy

- On the PC everything is stored in `%LOCALAPPDATA%\MAS`, and on the phone inside MAS itself. There is no account.
- Notifications are shown, not stored and not sent.
- **When MAS goes online:**
  - **Sync:** once you link a device, an encrypted copy of your data is kept in the MAS mailbox on Cloudflare. If you start on the phone, the copy is there from the beginning. The mailbox does not have the key.
  - **A project you share** and its files, encrypted, with the name and picture its members see.
  - **Phone notifications**, if you turn them on, come through Apple, Google or whoever runs your browser's notifications. Their text is encrypted.
  - **Updates:** the PC reads one small file from the MAS page on GitHub once a day. It sends none of your data. Turn it off in Settings, General, Updates.
  - **Google Calendar**, if you add its link: your PC reads it straight from Google. If you link a phone, it gets the events encrypted. The link itself stays on the PC.
  - **iPhone app icons** from Apple's App Store, if you link an iPhone over Bluetooth. Turn it off with "App icons from the App Store".
- App usage tracking, clipboard history and starting with Windows are off until you turn them on.

[What each file holds](docs/privacy.md) (Arabic)

## Update and uninstall

From 2.2 on, the notch and the Today page tell you when a new version is out. Press "Update now" and MAS downloads it and comes back by itself, or "Later". Nothing is downloaded or installed until you press. From 2.0 or 2.1, download 2.2 by hand once and run it over the old version. Your data stays. The phone updates itself when you open it online.

To uninstall, stop syncing in Settings first if you use it, so the encrypted copy is deleted, then remove MAS from Windows Settings, Apps. Your data is kept: delete `%LOCALAPPDATA%\MAS` if you do not want it.

## Known limits

Prayer times cover 150 Saudi cities and governorates, in Saudi time. MAS on the phone is new: it has been tried on one iPhone and one Android phone, and sharing and files hardly at all between real phones. It has no widgets and no Dynamic Island. Google Calendar is read-only and refreshes every 15 minutes, and on the phone only while the PC that has the link is running. If you lose every device and the recovery code, your data is gone. Only an iPhone can show its notifications in the notch. Shared projects have no comments. Most Bluetooth adapters and screen setups are untested.

## Report a problem

[Open an issue](https://github.com/QASWAR-S2/MAS/issues/new/choose). `crash.txt`, `start-log.txt`, `phone-log.txt` and `notify-log.txt` in `%LOCALAPPDATA%\MAS` help. They hold times, app names or identifiers and text lengths, never the text itself. For a phone problem, say which phone and system version. Issues are public, so read a file before attaching it, and **do not attach `data.json`, `before-sync.json`, other files like them, anything from `backups`, `sync.bin` or `cal.bin`**: they hold your tasks and pages, your keys and your calendar link. Never post a picture of a link code or a recovery code.

## Source and licences

The source code is not published. Third-party parts and their licences are in [THIRD-PARTY.md](THIRD-PARTY.md). MAS is not affiliated with Apple or Microsoft.

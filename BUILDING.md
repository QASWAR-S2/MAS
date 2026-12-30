# Building MAS

`app/` is the Windows program (C++ with the page inside it), `phone/` is the page for the phone and the browser, made from the same parts.
The code is written tightly, on purpose: long lines and few comments. The comments say why, not what.

The mailbox server that carries encrypted data between devices is not in this repository. Without it a build of yours works on one PC;
sync and shared projects speak to the server of the original MAS. For your own published version, run a server of your own (`app/mail` addresses are in `app/share.cpp` and `phone/web/sync.js`).

## The Windows program, built on Linux

Needs: `g++-mingw-w64-x86-64` (C++20), `python3`, `nsis`, and for `MAS-Phone.exe` the C++/WinRT headers of Microsoft
(`pip download winrt-sdk`, unzip, then `export WINRT=/path/to/cppwinrt`).

    cd app
    python3 bundle.py      # the page and its texts -> app.built.html
    bash build.sh          # MAS.exe and MAS-Phone.exe
    makensis installer.nsi # MAS-Setup.exe

`build.sh` prints `update key: NONE` here, and that is right: only the owner's builds look for the owner's updates.

## The page for the phone

    cd phone/tools && npm ci && cd ..
    python3 build.py       # -> phone/public and phone/public-dev

## Tests

    node app/test/act.mjs  # what the assistant can do to the data
    node app/test/aie.mjs  # the talk with OpenAI and Anthropic, against stand-ins

## The assistant

`app/ai.cpp` keeps the accounts (encrypted for the Windows user) and sends the questions, `app/ai.js` holds the conversation, `app/act.js` is what it may do.
Sign in with ChatGPT uses the plan of the person who signs in, with their permission, and only for what they ask.

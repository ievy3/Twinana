# Building Twinana

[Back to the README](../README.md)

- [Build](#build)
- [Release](#release)
- [Client ID](#client-id)
- [What has been checked](#what-has-been-checked)

## Build

In Ubuntu 24.04 on WSL. The compilers and the list of ARM packages need administrator rights, once:

```bash
sudo dpkg --add-architecture arm64
sudo sed -i 's/^Types: deb$/&\nArchitectures: amd64/' /etc/apt/sources.list.d/ubuntu.sources
printf 'Types: deb\nArchitectures: arm64\nURIs: http://ports.ubuntu.com/ubuntu-ports/\nSuites: noble noble-updates noble-security\nComponents: main universe\nSigned-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg\n' | sudo tee /etc/apt/sources.list.d/arm64.sources
sudo apt update && sudo apt install g++ make curl python3 g++-aarch64-linux-gnu libc6-dev:arm64
```

Everything after that runs without them, and downloads only into `~/.cache/banana-twitch` (about 1 GB).

```bash
bash tools/setup-build.sh          # once
make test                          # unit tests
python3 tests/put_update.py /tmp   # an update being put in place, after a cut at every step
make signin                        # sign-in tests: start tests/mock_twitch.py, then see tests/signin.cpp
bash packaging/build-bundle.sh     # the zip for the handheld
python3 tools/check-lang.py        # are the translations whole?
make && TWINANA_FONTS=~/.cache/banana-twitch/bundle/Twinana/share/twinana/fonts bash tools/wsl-run.sh twinana   # two windows on the PC
python3 tools/make-logo.py         # draws the logo again: the app's shapes, the icons and packaging/logo/*.svg
python3 tools/make-banner.py       # draws the banners again: packaging/banner (the README's head, and the picture for GitHub's social preview)
```

## Release

A release is a GitHub release with the tag `v<version>` and two files from `dist` attached under their names: `Twinana-<version>-aarch64.zip`, and `ffmpeg-7.1.1.tar.xz`, the source of the FFmpeg in it (FFmpeg's license asks for it). It must be a normal release, not a pre-release: the app doesn't look at those, while the Store would install one. `VERSION` holds the version, `REPOSITORY` the project on GitHub and `AUTHOR` the name in the credits.

`packaging/store` is what the BananaOS Store needs, for a pull request to its catalog: the entry (`catalog-entry.json`), the icon and three screenshots. The channels, games and chat in the screenshots, here and in `docs/img`, are made up.

GitHub shows `packaging/banner/twinana-social.png` where the project is linked. It has to be uploaded by hand, in the repository's Settings > General > Social preview.

## Client ID

Twitch wants every app to have its own Client ID. Twinana's is in the file `CLIENT_ID` and built in, so **the people who use the app need nothing**. Whoever publishes a changed version should register their own:

1. Sign in at <https://dev.twitch.tv/console/apps/create>. The account needs two-factor authentication.
2. Choose a name no other app has, `http://localhost:3000` as the OAuth redirect URL, and **Public** as the client type.
3. Put the Client ID into the file `CLIENT_ID` in this project and build again. Without building, it can go into `home/.config/twinana/client_id.txt` on the card.

The Client ID is not a secret. The app needs no Client Secret, so don't make one.

## What has been checked

On an RG DS and an RG DS Plus (both with BananaOS 0.8.1), on their real screens, started from the tile on the Apps shelf, for up to a few minutes at a time. The buttons and touches were made by a script through the handheld's own controls and touch screen, not by hand:
- Lists, categories, search page, settings, live streams and their chat, all in pictures the app took of its screens
- 480p at 30 frames: no pause to buffer and no falling behind, going by the log
- One live stream at 720p and 60 frames, for five minutes on each, going by the log: it never stopped to buffer. The RG DS showed 17,397 frames and left out 253 (98.6% shown), the RG DS Plus showed 17,555 and left out 130 (99.3%). That took a little over a quarter of the processor and about 190 MB of memory
- On the RG DS: watching by tapping a row, dragging a list, pause and back to live, next and previous stream, favorite, the bottom screen off and on with Select, and quitting with F + Start
- The brightness in Settings, F + volume, and the level shown for the volume keys. BananaOS keeps the brightness
- The sound device opens and takes the sound. Nobody listened

On the RG DS Plus, with an earlier version:
- It starts from the Ports list with a picture on both screens, the buttons work, and it quits cleanly
- A 1080p60 stream that Twitch offers in no smaller size stopped to buffer once
- Changing the language in Settings

On the RG DS Plus, separately:
- The menu memory helper, once, on the running menu: 320,804 KB before and 149,596 KB after, in 69 ms, and the menu went on as before
- An update being put in place, with a stand-in for the app, on the card: after being cut short at every step (`tests/put_update.py`; on the RG DS too)
- Installed on the Apps shelf by the Store's own tool, on the RG DS too
- Arabic words and joined emoji, in pictures taken there: they look as they do on the PC, except that an emoji made of several parts is shown by its first part

Checked on a PC, with the real Twitch unless it says otherwise:
- At 640×480 and 1024×768: lists, categories, favorites, search, settings, playback, chat, quality, next and previous stream, pause, and the messages shown without internet
- All ten languages at 640×480, and Finnish, Spanish, Russian, Italian, Simplified Chinese and Korean at 1024×768: nothing is cut or runs over. The language follows a handheld's settings file, and changing it in Settings changes the text and the keyboard at once
- Typing Chinese by touch, in both scripts
- Both color themes, the sleep timer (sped up) and recently watched
- With a real account: signing in with the code, staying signed in after a restart, renewing the sign-in, live lists longer than 30, search by the start of a name, and signing out
- Drawing with the GPU (OpenGL ES 2)
- Emotes of 7TV, BetterTTV and FrankerFaceZ, from the real services
- An update from a stand-in for GitHub: downloaded, taken up again after a cut connection, refused when damaged, and put in place at the next start, on both shelves
- With the BananaOS Store's own tool, in a made-up system: installing the zip, the app updating itself and the Store then showing that version, the Store's own update, and removing it
- The ARM program from the zip, in an emulator: lists, video, chat and a clean exit
- Only against a **mock server** written from Twitch's documentation: followed channels that are live, sending chat, and the alert when a channel goes live
- It needs no system library newer than BananaOS has (glibc 2.41)

Not checked:
- Sending chat to the real Twitch
- An update from a real release on GitHub: 0.6.0 is the first one, so there was nothing newer to update to
- On either handheld: sound by ear, the menu sounds too, touch by finger, long playback, battery use, the lid and sleep
- 720p at 30 frames, which Auto takes on the RG DS Plus when a stream has it: none came up

No ad came up during the tests, so the "Ad" mark was only checked by the unit tests. The translations and the keyboards have not been checked by native speakers.

<p align="center"><strong>English</strong> · <a href="README.ko.md">한국어</a></p>

<h1 align="center"><img src="packaging/banner/twinana-banner.svg" width="100%" alt="Twinana, an unofficial Twitch app for BananaOS"></h1>

<p align="center">
  <a href="https://github.com/ievy3/Twinana/releases/latest"><img src="https://img.shields.io/github/v/release/ievy3/Twinana?label=release&amp;labelColor=3e2a70&amp;color=facc3c" alt="Latest release"></a>
  <a href="https://github.com/ievy3/Twinana/releases"><img src="https://img.shields.io/github/downloads/ievy3/Twinana/total?label=downloads&amp;labelColor=3e2a70&amp;color=facc3c" alt="Downloads from GitHub"></a>
  <a href="https://github.com/Bananalinux/BananaLinux"><img src="https://img.shields.io/badge/BananaOS-0.7.0%2B-facc3c?labelColor=3e2a70" alt="BananaOS 0.7.0 or newer"></a>
  <a href="#tested-on"><img src="https://img.shields.io/badge/for-RG%20DS%20%C2%B7%20RG%20DS%20Plus-facc3c?labelColor=3e2a70" alt="For the RG DS and the RG DS Plus"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-facc3c?labelColor=3e2a70" alt="License: GPL 3.0 or later"></a>
</p>

<p align="center"><strong>Watch Twitch on your RG DS or RG DS Plus.</strong><br>An unofficial app for BananaOS: the stream on the top screen, the channels and the live chat on the bottom one.</p>

<p align="center"><a href="https://github.com/ievy3/Twinana/releases/latest"><strong>Download</strong></a> · <a href="#install">Install</a> · <a href="docs/guide.md">User guide</a> · <a href="docs/build.md">Build</a></p>

<p align="center">
  <a href="docs/img/watch.png"><img src="docs/img/watch.png" width="48%" alt="Watching: the stream on the top screen, the live chat with emotes on the bottom one"></a>
  <a href="docs/img/choose.png"><img src="docs/img/choose.png" width="48%" alt="Choosing: a preview of the chosen channel on the top screen, the list of live channels on the bottom one"></a>
</p>

<p align="center"><sub>Watching (left) and choosing a channel (right). The channels, the games and the chat in the pictures are made up.</sub></p>

<details><summary>Settings, and the light colors</summary>

<p align="center">
  <a href="docs/img/settings.png"><img src="docs/img/settings.png" width="48%" alt="The settings on the bottom screen"></a>
  <a href="docs/img/light.png"><img src="docs/img/light.png" width="48%" alt="The chat in light colors"></a>
</p>
</details>

Twinana was made from the start for BananaOS, to stream Twitch on the RG DS and the RG DS Plus. Its pages are laid out for their two screens, and it works with the buttons and by touch. The same download is for both handhelds.

## What it does

**Watching**

- **Smooth 720p on both handhelds.** A live stream at 720p and 60 frames ran for five minutes on each without stopping to buffer. On the RG DS you choose 720p yourself, because Auto stops at 480p there.
- **No account needed** for popular streams, categories, favorites and reading the chat.
- **L and R** go to the previous and the next stream.
- **An alert when a favorite goes live** while the app is open, a list of recently watched channels, and a sleep timer.

**Chat and your account**

- **Live chat below the stream**, with emotes from Twitch, 7TV, BetterTTV and FrankerFaceZ as still pictures.
- **Sign in with a code on your phone** to write in chat, see the channels you follow and search by the start of a name. You never type your password on the handheld.
- **On-screen keyboards for 18 languages.**

**Made for the handheld**

- **In 10 languages:** English, German, Spanish, Finnish, Italian, Brazilian Portuguese, Russian, Simplified and Traditional Chinese, and Korean. The app starts in the language the handheld is set to.
- **Volume and brightness.** The top screen shows the level when you change it. In Settings you can set the brightness of each screen.
- **Light and dark colors**, and menu sounds with their own volume.
- **More memory for the stream** on the RG DS Plus. When the app starts, BananaOS's home menu gives back memory it no longer uses. The menu went from 320 MB to 150 MB when this was first tried. This part is only for BananaOS 0.7.0, 0.8.0 and 0.8.1, and can be turned off in Settings.
- **Updates from inside the app**, in Settings > About and updates.

## Install

You need BananaOS 0.7.0 or newer, Wi-Fi, and about 40 MB free on the card.

**From the BananaOS Store:** Twinana isn't listed there yet. Once it is, choose it in the Store, and it appears on the **Apps** shelf.

**By hand**, on the **Ports** shelf:

1. Download `Twinana-<version>-aarch64.zip` from the [latest release](https://github.com/ievy3/Twinana/releases/latest) and unzip it.
2. Copy `Twinana.sh`, the `Twinana` folder and the `media` folder into `roms/ports/` on the SD card, as they are: over Wi-Fi with BananaOS's file sharing (**Settings > Network**), or with a card reader. If there is a `media` folder already, keep it and only add `media/box/Twinana.png` to its `box` folder.
3. Open **Twinana** in the handheld's Ports list. If it isn't there, restart the handheld.

The guide also says how to [install it over the network](docs/guide.md#install-over-the-network) and how to [update, move or remove it](docs/guide.md#update-move-or-remove).

## Buttons

| Button | In the lists | While watching |
|---|---|---|
| A | Watch or open | Pause, or back to the live stream |
| B | Back | Back to the lists |
| X | Add to favorites, or remove | The same |
| Y | Language of the streams | Quality and sleep timer |
| L / R | Tabs | Previous or next stream |
| Start | Refresh | Write in chat, signed in |
| F + volume | Brightness | Brightness |
| F + Start | Quit | Quit |

The bottom screen can also be tapped, and dragged to scroll. [All the buttons](docs/guide.md#buttons)

## Tested on

An **RG DS** and an **RG DS Plus**, both with BananaOS 0.8.1. The lists, streams at 480p and 720p, and reading the chat work on both.

Twinana is new. The tests were made by a script, and none ran longer than five minutes. Still to be checked by a person: the sound, touch, longer playback, battery use, closing the lid, updating from GitHub, and writing in the real Twitch chat. [Everything that was checked](docs/build.md#what-has-been-checked)

**Something doesn't work?** Please [open an issue](https://github.com/ievy3/Twinana/issues) with your handheld and BananaOS version. If you can, attach `log.txt`, `launcher.txt` and `crash.log` from `home/.config/twinana` on the card. They name the channels you watched, and favorites or followed channels that went live. **Never share `account.conf`** from the same folder: it holds your sign-in.

## Good to know

- **Quality:** Auto goes up to 480p on the RG DS, whose screens are 640×480, and up to 720p at 30 frames on the RG DS Plus. A channel that offers only its original quality is played in that. Press Y while watching to choose it yourself. BananaOS has no video acceleration, so above 720p a stream may stutter.
- **Ads** that Twitch puts into a stream are played.
- **Unofficial:** streams are opened through addresses that Twitch's own website uses. If Twitch changes them, playback can stop working, and Twitch's terms don't promise that this is allowed.
- **Your sign-in is stored unencrypted on the card.** Before giving the card to anyone, sign out and delete the folder `home/.config/twinana`: it also holds the channels you watched.

## License and credits

Twinana is made by [Noctil Patchworks (@ievy3)](https://github.com/ievy3) and is free software under the [GNU General Public License](LICENSE), version 3 or any later version. It comes without any warranty.

It uses FFmpeg (LGPL 2.1), code for the handheld from [banana-os-app-dev-guide](https://github.com/tonywei92/banana-os-app-dev-guide) (MIT), `menutrim`, which has the home menu give back memory, first written for [Peel 3DS](https://github.com/ievy3/Peel) and included here (GPL 3.0 or later), stb_image, QR Code generator, the Noto and DejaVu fonts, and word lists made from ICU's. These parts keep their own licenses: [the list](packaging/licenses/THIRD-PARTY.txt).

Twinana is not made by, or affiliated with, Twitch.

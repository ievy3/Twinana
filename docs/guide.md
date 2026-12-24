# User guide

[Back to the README](../README.md)

- [Install over the network](#install-over-the-network)
- [Update, move or remove](#update-move-or-remove)
- [Buttons](#buttons)
- [Keyboard](#keyboard)
- [Signing in](#signing-in)
- [Settings](#settings)
- [Quality and ads](#quality-and-ads)
- [Translations](#translations)
- [If something goes wrong](#if-something-goes-wrong)

## Install over the network

With SSH turned on in BananaOS, a PC with Python 3 can put the app on the **Apps** shelf (in WSL or Git Bash on Windows):

1. Download or clone this project.
2. Make a folder `dist` in it and put `Twinana-<version>-aarch64.zip` from the [release](https://github.com/ievy3/Twinana/releases/latest) with the same version there.
3. Run `bash tools/push-handheld.sh root@<handheld's IP>`.

The zip is handed to the handheld's own Store tool, so the app lands on the shelf just as one from the Store does. As long as the Store doesn't list Twinana, it can't update or remove such a copy. The app updates itself, and the same command with `remove` at its end takes it off again.

## Update, move or remove

**Update.** Settings > About and updates looks for a new version, downloads it and restarts the app with it. The app also looks by itself a few seconds after it opens; that can be turned off there. This works on both shelves. Once the Store lists Twinana, it shows the version the app has updated itself to, and can update it as well.

New versions come from this project's releases on GitHub. The download is checked against the SHA-256 GitHub gives for it. Nothing changes until the next start, when the new files are put in place before the app opens. If the power goes in the middle of that, the start after it does it again from the beginning. An update needs about 120 MB free on the card.

**Move from Ports to Apps.** Install it on the Apps shelf, then delete the copy in Ports as described below. Both use the same settings.

**Remove.** On the Apps shelf, use the Store (or the command above). In Ports, delete `Twinana.sh`, the `Twinana` folder and `media/box/Twinana.png` from `roms/ports/`. Other apps keep their pictures in `media` too, so leave the rest of it.

Settings, favorites, the recently watched channels, the logs and **the sign-in** are kept apart from the app, in `home/.config/twinana` on the card. They stay there after an update and after removing the app. **If someone else will have the card, sign out first and then delete that folder.**

## Buttons

| Button | In the lists | While watching |
|---|---|---|
| D-pad | Move | Up/Down: scroll the chat |
| A | Watch / open | Pause / back to the live stream |
| B | Back | Back to the lists |
| X | Favorite | Favorite |
| Y | Live and Browse: stream language. Search: clear the recently watched (B first, to leave the keyboard) | Quality and sleep timer |
| L / R | Tabs | Previous / next stream |
| L2 / R2 | | Chat text size |
| L3 | | Whole picture / fill the screen |
| Start | Refresh | Write in chat (signed in) |
| Select | Bottom screen off (any button lights it) | The same |
| Volume | Volume. The top screen shows how loud it is | The same |
| F + volume | Brightness of both screens. The top screen shows how bright they are | The same |
| F + Start | Quit | Quit |

The bottom screen can be tapped, and dragged to scroll. Closing the handheld pauses the stream. Settings > Button guide shows the app's own buttons on the handheld.

## Keyboard

A types, B deletes, X changes the language, Y is Shift, Start sends or searches, L closes it (in chat).

It starts in the app's language, except in Search while you're signed out: a channel's id is in Latin letters. X switches between that language and English, and the globe chooses another.

English, Korean, Japanese, Spanish, Portuguese, French, German, Finnish, Italian, Polish, Turkish, Russian, Ukrainian, Thai, Arabic, Vietnamese, Simplified Chinese, Traditional Chinese.

- Korean puts syllables together as you type.
- Vietnamese tones can be typed after the vowel or at the end of the word, where they find their vowel.
- Japanese types hiragana and katakana. It can't turn them into kanji.
- Chinese is typed in pinyin (*v* for *ü*), for the traditional characters too. The words appear in the top row: tap one, or press Y or the space key for the first. ▶ shows more. A long sentence typed in one go may be parted wrongly: choose the words as you go. Start sends letters that weren't turned into a word as they are.

## Signing in

Open **Twitch account** in Settings. No password is ever typed on the handheld: scan the QR code with a phone, or go to `twitch.tv/activate`, check the code and allow it. This is Twitch's official device code sign-in.

The app asks for two permissions only: to read the channels you follow (`user:read:follows`) and to write in chat (`user:write:chat`).

| | Signed out | Signed in |
|---|---|---|
| Lists | Up to 30 | Go on as you scroll |
| Search | A channel's exact id, or a category's exact name | The start of a channel's or category's name |
| Third tab | Favorites on this handheld | Live channels you follow, and favorites |
| Chat | Read | Read and write. Messages that name you are highlighted, and tapping one starts an answer to its writer |

Signing in doesn't let the app follow or unfollow (Twitch doesn't offer that to apps), skip ads, or open subscriber-only streams.

The sign-in is stored **unencrypted** in `home/.config/twinana/account.conf` on the card. **Before giving the card to anyone, sign out and delete that folder.** After 30 days without use you have to sign in again.

## Settings

- **Language**: English, German, Spanish, Finnish, Italian, Brazilian Portuguese, Russian, Simplified and Traditional Chinese, and Korean. It starts as the handheld is set.
- **Emotes in chat**: Twitch's, 7TV's, BetterTTV's and FrankerFaceZ's, as still pictures. Where a picture can't be had, or takes too long, the emote's name is written instead. With "Twitch's only", the other three services aren't asked for anything.
- **Top and bottom brightness**: each screen's own, from 10 to 100%. These are BananaOS's levels, so they stay after you quit. F + volume changes both screens at any time.
- **Menu sounds** have their own volume. They start on or off as BananaOS's own menu sounds are, and are never heard over a stream.
- **Say when a favorite goes live**, or a channel you follow if you're signed in. The app looks every 3 minutes while it's open, but not while a stream is paused. Tap the alert to watch.
- **Sleep timer**: 15, 30, 60, 90 or 120 minutes, here or with Y while watching. It pauses the stream and turns the bottom screen off.
- **Reclaim menu memory**: when the app starts, BananaOS's home menu, which stays open behind it, is made to give back memory it no longer uses. It's on by default, and does something only on the RG DS Plus with BananaOS 0.7.0, 0.8.0 or 0.8.1. It's part of Twinana, so no other app is needed.

**Recently watched** channels are on the Search tab while the search box is empty.

## Quality and ads

BananaOS has no video acceleration, so the processor does all the decoding. Auto goes up to 480p on the RG DS and 720p at 30 frames on the RG DS Plus. If a stream has 720p only at 60 frames, Auto takes 480p. A channel that offers nothing but its original quality is played in that. You can also choose the quality yourself, up to the channel's original. A stream at 720p and 60 frames ran for five minutes on each handheld without stopping to buffer. Above 720p a stream may stutter.

Ads that Twitch puts into a stream are played, and marked "Ad".

Streams are opened through the unofficial addresses Twitch's own website uses. If Twitch changes them, playback can stop working, and Twitch's terms don't promise that this is allowed.

## Translations

The translations and the keyboards were not checked by native speakers. Corrections are welcome.

A language is one file, `assets/lang/<code>.tsv` (on the card: `Twinana/share/twinana/lang`), with the English line, a tab and the translation on each line. The codes are BananaOS's. Lines that begin with `#:` give the language's name and how it writes numbers.

To correct a line or to add a language on the handheld, put a file of that name into `home/.config/twinana/lang` on the card. Its lines go before the app's, a new language appears in Settings by itself, and an update leaves it alone. `python3 tools/check-lang.py` finds missing lines and lost button names.

BananaOS's text library can't join letters or put emoji together. The app joins Arabic letters itself there, and shows an emoji made of several parts (a skin color, a family) by its first part.

## If something goes wrong

`log.txt`, `log.prev.txt`, `launcher.txt` and `crash.log` are in `home/.config/twinana` on the card. Please [open an issue](https://github.com/ievy3/Twinana/issues) with them, the handheld's model and the BananaOS version. The logs name the channels you watched, and favorites or followed channels that went live. **Never share `account.conf`**, which is in the same folder: it holds your sign-in.

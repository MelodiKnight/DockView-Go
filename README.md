<p align="center"><img src="docs/banner.png" alt="DockView Go: your Switch game on Discord, no PC needed"></p>

<p align="center">
  <img src="https://img.shields.io/badge/Switch-Atmosph%C3%A8re-0ab9e6?style=flat-square&labelColor=12141d" alt="Switch with Atmosphère">
  <a href="../../releases/latest"><img src="https://img.shields.io/github/v/release/MelodiKnight/DockView-Go?style=flat-square&labelColor=12141d&color=ff3c28&label=download" alt="Newest version"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-6b7280?style=flat-square&labelColor=12141d" alt="MIT licence"></a>
</p>

<p align="center">
  <b>Shows the game you play on your modded Switch on your Discord profile.</b><br>
  At home or away, on any Wi-Fi. Your PC can stay off.
</p>

<p align="center">
  <a href="#set-up">Set up</a> &nbsp;·&nbsp; <a href="#choose-what-friends-see">What friends see</a> &nbsp;·&nbsp; <a href="#privacy">Privacy</a> &nbsp;·&nbsp; <a href="#good-to-know">Good to know</a> &nbsp;·&nbsp; <a href="https://github.com/MelodiKnight/DockView">DockView for PC</a>
</p>

<p align="center"><img src="docs/home.png" width="760" alt="The start screen with five tiles: Status, What to show, Icons, Account and Help"></p>
<p align="center"><sub>The app's own screens, with example values. Game shown: Hollow Knight: Silksong, © Team Cherry.</sub></p>

> [!IMPORTANT]
> **Unofficial. Not affiliated with, authorised or endorsed by Nintendo or Discord.** Nintendo Switch is a trademark of Nintendo.
> You need a console that can already run homebrew. Please don't ask for help with modifying one here.

## Why DockView Go

| What you get | How |
|---|---|
| 🎮 **The game is the title** | With its icon, playing time, total hours, and docked or handheld |
| 🖼️ **Icons from your own console** | Homebrew and custom icons too |
| ⏸️ **Knows when you pause** | HOME Menu, eShop, Album and sleep mode show the game as paused |
| 📱 **Login with your phone** | Scan a code, done. No password on the console |
| 👆 **Buttons and touch** | And all switches in the Tesla overlay, without leaving the game |
| 🪶 **Starts by itself** | A small module does the work, so you can close the app |

## Choose what friends see

<p align="center"><img src="docs/pages.png" alt="Left: the page What to show, with a preview and a switch for each part. Right: the page Icons, with the icons that were sent"></p>
<p align="center"><sub>Left: turn each part on or off, with a preview. Right: the icons. Games shown: Hollow Knight: Silksong © Team Cherry, Celeste © Maddy Makes Games, Pizza Tower © Tour De Pizza.</sub></p>

Turn off the game's name, and Discord only says that you play something. The battery saver looks less often and takes the status away in sleep mode.

## Set up

### 1. Copy it to the SD card

Get `dockview-go-….zip` from the [newest release](../../releases/latest), copy what is inside to the SD card, and restart the console.

### 2. Log in

Open **DockView Go** in the Homebrew Menu, then **Account > Log in with Discord**. Scan the code with your phone, or type it at discord.com/activate.

<p align="center"><img src="docs/phone.png" alt="Left: the code for logging in. Right: the code for sending the webhook link from the phone"></p>
<p align="center"><sub>Left: logging in. Right: sending the webhook link from your phone.</sub></p>

### 3. Add icons (optional)

Discord only shows pictures that are online, so the icons go to a webhook in a Discord server of yours.

1. In your server, open **Server Settings > Integrations > Webhooks**, make a new one and copy its link.
2. In the app, open **Icons > Webhook link**, scan the code and paste the link on your phone.
3. Choose **Send new icons**. New games send theirs on their own later.

<details>
<summary><b>Without a phone</b></summary>

Save the link in a text file on the SD card: `config/dockview-go/webhook.txt`.

</details>

## Privacy

- The login may set your activity and see your friends list. It can't read or send messages.
- Login and webhook link are stored on the SD card. Don't share the folder `config/dockview-go`. Whoever has the webhook link can post there.
- The page for your phone is only there while its screen is open, and only in your home network.
- It talks to Discord, and to GitHub when it looks for updates. Every connection checks who answers. It never contacts Nintendo.

## Good to know

- Discord has no public documentation for setting a status this way. It can stop working at any time, and nobody can promise that Discord is fine with it. Use it at your own risk.
- [DockView](https://github.com/MelodiKnight/DockView) on your PC can show your game on Discord too. From version 0.9.3 it stays quiet while DockView Go is running, so update its module as well. With other Discord modules the game can appear twice.
- An open `.nro` is shown as "Homebrew", because the console doesn't say which one it is.
- Something isn't working? **Help > Find a problem** checks everything.

<details>
<summary><b>Remove it</b></summary>

Choose **Log out** on the Account page. Then delete these from the SD card and restart:

- `atmosphere/contents/420000000000D0CD`
- `config/dockview-go`
- `switch/dockview-go.nro`
- `switch/.overlays/dockview-go.ovl`

</details>

<details>
<summary><b>Build it</b></summary>

You need devkitPro with `switch-dev switch-curl switch-libjson-c switch-sdl2 switch-sdl2_ttf switch-sdl2_image`. Then run `make dist`; the files are in `out/`.
`tests/run.sh` checks the parts that don't need a console.

</details>

## Licence

MIT, see [LICENSE](LICENSE). The overlay contains libtesla, so that file is GPL-2.0-or-later. All libraries are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

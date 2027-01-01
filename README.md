<div align="center">

<img src="docs/house.svg" alt="Golden LAN house and keyhole" width="104">

# Hello Neighbor Online

**LAN co-op for Android** · 2–4 players · Wi-Fi or mobile hotspot

[**Get the 0.4 installer**](https://github.com/aboba017/hello-neighbor-online/releases/download/v0.4/HelloNeighbor-LAN-0.4.apk) &nbsp; · &nbsp; [Release notes](https://github.com/aboba017/hello-neighbor-online/releases) &nbsp; · &nbsp; [По-русски](README.ru.md)

</div>

Explore the Neighbor’s house with friends. One phone hosts the session, picks the act and shares the world with up to three other players. Everyone has their own controls, inventory and name tag.

> **0.4** · Watch the Act I intro together and regroup at the window. Update every device before joining. Older versions use a different LAN protocol.

## Before you install

The release APK is an **offline mod installer**. It uses your own copy of Hello Neighbor. It contains no playable game and downloads nothing. The installer supports English and Russian. The in-game LAN panel uses Russian labels, listed below.

| Requirement | Supported |
| --- | --- |
| Device | Android 8.0 or later, ARM64, capable of running the base game |
| Game | Hello Neighbor 2.3.55, build 648, matching single-file APK |
| Storage | Allow about 4 GB of free space for the output and installation |
| Party | Matching mod version on every device, one trusted local IPv4 network |

<details>
<summary>Check the exact base APK</summary>

The original APK must have the following SHA-256. Different store packages, split APKs and other repacks can share the same version number and still be incompatible.

```text
75d3960fa09ce118d19810871872a20d0023cfe08da012a7f08b4b59a0044e8c
```

On Windows, run `Get-FileHash .\game.apk -Algorithm SHA256`. The installer also checks this automatically before it creates a file.

</details>

## Play together

1. **Install the mod.** Open the release APK, tap **Choose game APK**, and select your matching base file. Save the LAN edition to Downloads. Open the saved **HelloNeighbor-LAN-0.4-arm64.apk** in Files and install it. Launch **Hello Neighbor • LAN**.
2. **Join the same network.** Use the same Wi-Fi or connect the other phones to one phone’s hotspot. In the main menu open **КООП • LAN**. Accept or change your nickname. Use different names.
3. **Create or find the lobby.** The host taps **Создать лобби**. Friends tap **Найти лобби** and choose the host. If discovery is blocked, tap **Ввести IP хоста** and enter the IPv4 address shown in the lobby.
4. **Start together.** Wait for everyone to reach the main menu and join. The host chooses Act I, II, III or the Finale and taps **Начать**. To add someone later, the host returns the group to the lobby first.

**At a story trigger** the first arrival waits. Others can walk over or tap **Телепортироваться к игрокам**. If you skip a supported movie, your game waits until the others finish or skip. The counter updates if someone leaves.

**Known issue in 0.4** — some items, including the trash can lid, appear beside the remote player's hand. The grip is still experimental.

## How the network works

| Layer | What it does |
| --- | --- |
| UDP 38472 | A local broadcast finds open rooms. Hosts reply with their nickname and player count. Direct IP skips discovery. |
| TCP 38471 | Each client connects to the host. Ordered messages carry membership, readiness, chapter selection and game snapshots. New snapshots replace queued older ones. |
| Android and UE4 | Java handles sockets and the overlay. JNI passes bounded binary packets to C++ on the Unreal Engine game thread. |
| World state | The host supplies the Neighbor and world state. Clients report movement, inventory, nearby interactions and released objects. The host validates and relays changes. |

The mod needs no account, public matchmaking service or port forwarding. LAN traffic is unencrypted and there is no lobby password. Use a private network you trust. Closing the host ends the session.

## Troubleshooting

- **No lobby appears** — switch off guest-network isolation, check that devices can reach each other, then try the host’s IP.
- **Start stays disabled** — check that at least two people joined with the same version and have finished loading the main menu.
- **A name is taken** — leave the lobby, open **Настройки** in the LAN panel, and change your nickname. In-game renaming is disabled.
- **Installation fails** — verify the exact source file, free space and signing compatibility. The LAN edition has its own app ID and save data. Uninstalling it removes its local saves. Removing just the installer leaves the LAN game intact.

## Project

[Build and test](docs/BUILD.md) · [Version history](CHANGELOG.md) · [Report a bug](https://github.com/aboba017/hello-neighbor-online/issues)

An unofficial fan project by [@aboba017](https://github.com/aboba017). Hello Neighbor and its assets belong to their respective owners. Built with Android SDK/NDK, Java, C++ and the game’s UE 4.27.2 runtime. Co-op research reference — [Co-op Anything](https://github.com/cranebeaker/coop-anything).

**This multiplayer mod was developed by OpenAI Codex (GPT-6) for @aboba017.**

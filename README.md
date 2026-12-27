# UNA Nightface – Custom Firmware for the UNA Watch

*[English version below](#english)*

<p align="center"><img src="docs/watchface.png" width="300" alt="Das neue Watchface: Uhrzeit groß in der Mitte, Messwerte darüber und darunter"></p>

## Deutsch

Inoffizieller Fork der [UNA-Watch-Firmware](https://github.com/UNAWatch/una-kernel-public) mit einem neuen Standard-Watchface und einer Beleuchtung, die sich nach der Sonne richtet.

### Neues Standard-Watchface

Ersetzt das eingebaute Watchface und zeigt alles auf einen Blick, in einer eigenen Pixelschrift auf Basis von Silkscreen:

- Uhrzeit und Datum
- Sonnenaufgang und Sonnenuntergang
- Puls und Ruhepuls
- Temperatur, Luftdruck und Höhe
- Gelaufene Kilometer und Kalorien (aus den Schritten geschätzt)
- Akkustand in Prozent

Unbekannte Werte erscheinen als `--`. Die Sonnenzeiten brauchen einen Standort vom Handy, Kilometer und Kalorien brauchen Körpergröße und Gewicht. Die Temperatur misst der Sensor im Gehäuse, am Handgelenk liegt sie deshalb über der Lufttemperatur.

Zum Stromsparen werden die Werte gesammelt beim Minutenwechsel gezeichnet, statt das Display mehrmals pro Minute zu beschreiben.

### Modus „Nur nachts“

<p align="center"><img src="docs/night-only.png" width="480" alt="Der Schalter „Nur nachts“ im Beleuchtungsmenü, auf Deutsch und Englisch"></p>

Neuer Schalter unter **Optionen → Beleuchtung**. Ist er an, schaltet das Heben des Arms die Beleuchtung nur zwischen Sonnenuntergang und Sonnenaufgang ein. Tagsüber ist das Display auch ohne Licht lesbar.

- Die Tasten schalten das Licht weiterhin jederzeit ein.
- Ohne Standort funktioniert die Geste den ganzen Tag.
- Ab Werk ist der Schalter aus.

### Sturmwarnung

Neuer Schalter unter **Optionen → Sensoren**, ab Werk aus. Fällt der Luftdruck innerhalb von drei Stunden um 4 hPa, meldet sich die Uhr mit einer Benachrichtigung.

- Schnelle Druckänderungen durch Treppen, Fahrstuhl oder Bergfahrten werden herausgerechnet.
- Beim Gehen pausiert die Auswertung. Auf langen Wanderungen kann die Warnung deshalb zu spät oder gar nicht kommen: Verlass dich dort nicht auf sie.
- Im Schlafmodus und bei stummgeschalteten Meldungen kommt die Warnung lautlos.

### Schlafdauer

<p align="center"><img src="docs/sleep-de.png" width="480" alt="Links die Karte am Morgen mit Schlafdauer, Zeitraum und Unterbrechungen, rechts die letzte Nacht in der Übersicht"></p>

Neuer Schalter unter **Optionen → Sensoren**, ab Werk aus. Die Uhr schätzt aus Bewegung, Puls und Hautkontakt, wie lange du geschlafen hast. Etwa zehn Minuten nach dem Aufstehen zeigt sie es auf einer stillen Karte über dem Watchface: Dauer, Zeitraum und Unterbrechungen. Eine beliebige Taste schließt die Karte, nach vier Stunden verschwindet sie von selbst. Dauer und Zeitraum der letzten Nacht stehen danach in der Übersicht (Glances) direkt unter den Mitteilungen, bis zum nächsten Neustart der Uhr.

- Die Werte sind eine Schätzung und auf fünf Minuten gerundet. Ruhiges Liegen, etwa bei einem Film im Bett, kann als Schlaf zählen.
- Die Schwellen sind erste Annahmen und noch nicht an echten Nächten geprüft.
- Eine Nacht beginnt zwischen 19 und 7 Uhr und braucht mindestens drei Stunden Schlaf. Wer tagsüber schläft, bekommt keine Karte.
- Mittags schreibt die Uhr ein Protokoll nach `Log/Sleep/` auf ihren eigenen Speicher: pro Minute Bewegung, Schritte, Puls und Trageerkennung. Die letzten 30 Tage bleiben erhalten.

### E-Bike-Akku

Neuer Schalter unter **Optionen → Sensoren → E-Bike**, ab Werk aus. Ist er an, verbindet sich die Uhr mit deinem Shimano-E-Bike und zeigt dessen Akkustand auf dem Watchface unter **BIKE**, an der Stelle des Sonnenuntergangs. Ohne Verbindung steht dort wieder der Sonnenuntergang.

- Beim ersten Einschalten sucht die Uhr nach dem Rad: Rad einschalten und es in der Liste auswählen. Gelöscht wird es unter **Geräte**.
- Getestet ist das Protokoll mit einem Shimano EP801. Andere Shimano-Antriebe, die den Bluetooth-Akkudienst anbieten, sollten auch gehen.
- Die Uhr kann den Akkustand nicht abfragen, nur mitlesen, wenn das Rad ihn meldet. Das Rad meldet ihn, wenn er sich ändert. Bis dahin steht dort `--`.
- Das Rad nimmt nur eine Verbindung an: Ist E-Tube Ride oder ein Fahrradcomputer verbunden, findet die Uhr es nicht.
- Ein in E-Tube Project gesetztes Bluetooth-Passwort verhindert vermutlich die Verbindung.
- Die Uhr hat nur eine Verbindung für Zubehör. Solange der Schalter an ist, verbindet sie keinen Brustgurt, und Trainings bekommen den Puls vom Handgelenk.
- Ist der Schalter an und das Rad aus, sucht die Uhr alle 30 Sekunden kurz nach ihm. Das kostet etwas Akku: Schalte ihn nach der Fahrt aus.

### Außerdem

- Deutsche Menüs, umschaltbar unter **Settings → Language**

### Hinweise

- Der Fork basiert auf UNAs Kernel `v1.9.0`.
- Getestet mit den Unit-Tests und im Simulator. Der Stromverbrauch wurde nicht gemessen.
- Installation auf eigene Gefahr. Bauen und Installieren funktionieren wie im Original, siehe [unten](#building). Dabei den Branch `main` dieses Forks klonen: Das Tag `v1.9.0` ist UNAs Original ohne die Änderungen.
- Dieses Projekt steht in keiner Verbindung zu UNA Watch Ltd.

---

## English

Unofficial fork of the [UNA Watch firmware](https://github.com/UNAWatch/una-kernel-public) with a new default watch face and a backlight that follows the sun.

### New default watch face

Replaces the built-in face and shows everything at a glance, in a custom pixel font based on Silkscreen:

- Time and date
- Sunrise and sunset
- Heart rate and resting heart rate
- Temperature, air pressure and altitude
- Distance walked and calories (estimated from your steps)
- Battery level in percent

Unknown values show as `--`. The sun times need a location from the phone; distance and calories need your height and weight. The temperature comes from the sensor inside the case, so on the wrist it reads above the air temperature. The labels on the face are in German.

To save power, the values are drawn together when the minute changes instead of writing to the display several times a minute.

### Night Only mode

A new switch under **Settings → Backlight**. When it is on, raising your wrist turns on the backlight only between sunset and sunrise. In daylight the display is readable without it.

- The buttons still turn on the light at any time.
- Without a location, the gesture works all day.
- The switch is off by default.

### Storm alert

A new switch under **Settings → Sensors**, off by default. When the air pressure falls by 4 hPa within three hours, the watch shows a notification.

- Fast pressure changes from stairs, lifts or mountain roads are filtered out.
- The evaluation pauses while you walk. On long hikes the alert can come late or not at all, so do not rely on it there.
- In sleep mode and with alerts muted, the warning arrives silently.

### Sleep time

<p align="center"><img src="docs/sleep-en.png" width="480" alt="Left: the morning card with sleep time, time span and interruptions. Right: the last night in the glances"></p>

A new switch under **Settings → Sensors**, off by default. The watch estimates how long you slept from motion, heart rate and skin contact. About ten minutes after you get up, a silent card over the watch face shows the duration, the time span and the interruptions. Any button closes the card, and it disappears by itself after four hours. After that, the duration and time span of the last night stay in the glances, right below the notifications, until the watch restarts.

- The values are an estimate, rounded to five minutes. Lying still, for example with a film in bed, can count as sleep.
- The thresholds are first guesses and have not been checked against real nights yet.
- A night starts between 7 pm and 7 am and needs at least three hours of sleep. If you sleep during the day, you get no card.
- At noon the watch writes a log to `Log/Sleep/` on its own storage: motion, steps, heart rate and wear detection for each minute. The last 30 days are kept.

### E-bike battery

New switch under **Settings → Sensors → E-Bike**, off by default. When it is on, the watch connects to your Shimano e-bike and shows its battery on the watch face under **BIKE**, where the sunset is. Without a connection the sunset comes back.

- The first time you turn it on, the watch searches for the bike: switch the bike on and pick it from the list. Remove it under **Devices**.
- The protocol was checked on a Shimano EP801. Other Shimano drive units that offer the Bluetooth Battery Service should work too.
- The watch can't ask for the battery level, only listen when the bike sends it. The bike sends it when it changes; until then it shows `--`.
- The bike accepts one connection: while E-Tube Ride or a bike computer is connected, the watch won't find it.
- A Bluetooth passkey set in E-Tube Project probably prevents the connection.
- The watch has one connection for accessories. While the switch is on it connects no heart-rate strap, and workouts get heart rate from the wrist.
- With the switch on and the bike off, the watch looks for it briefly every 30 seconds. That costs some battery: turn it off after the ride.

### Also included

- German menus, selectable under **Settings → Language**

### Notes

- Based on UNA's kernel `v1.9.0`.
- Tested with the unit tests and in the simulator. Power consumption has not been measured.
- Install at your own risk. Building and installing work as in the original, see [below](#building). Clone the `main` branch of this fork: the tag `v1.9.0` is UNA's original without the changes.
- This project is not affiliated with UNA Watch Ltd.

---

# Original README: UNA Watch kernel

The firmware that runs on the UNA Watch. With it you can build the same kernel image that UNA Watch Ltd. releases, and install it on your watch.

Pull requests are welcome against `main`. To write apps for the watch, see the [UNA SDK](https://github.com/UNAWatch/una-sdk).

## What the build produces

| File | What it is | Install with |
| --- | --- | --- |
| `UnaWatch-Kernel_<version>.ota` | The kernel, encrypted for the watch's bootloader | The bootloader's USB drive, or the UNA app |
| `UnaWatch-Kernel_<version>.gld` | The same kernel, kept by the bootloader as the image to restore on a factory reset | The bootloader's USB drive |
| `UnaWatch-Kernel_<version>.hex` | Bootloader, shared C library and kernel together: the watch's whole flash | |

The `.ota` and `.gld` files are encrypted with the key in `una-bootloader/Software/Keys/SecurityKeys.pem`, which every UNA Watch's bootloader uses.

## Building

You need Docker and git. Clone the repository with its submodule, at the release you want:

```bash
git clone --recurse-submodules --branch v<version> https://github.com/UNAWatch/una-kernel-public.git
cd una-kernel-public
```

A fork may not have the release tags, and then `--branch v<version>` fails. To build from your fork, clone its default branch and fetch the tags from this repository:

```bash
git clone --recurse-submodules https://github.com/<your-account>/una-kernel-public.git
cd una-kernel-public
git fetch --tags https://github.com/UNAWatch/una-kernel-public.git
```

To build a release or another branch, check it out and update the submodule to match:

```bash
git checkout <tag or branch>
git submodule update --init --recursive
```

Then build it in the same container that UNA's releases are built in:

```bash
docker run --rm -v "$PWD:/workspace" xanderhendriks/stm32cubeide:16.0 bash -c \
    'apt-get update && apt-get install -y git && \
     git config --global --add safe.directory /workspace && \
     . /workspace/SDK/Utilities/Scripts/build-cube/find-cube.sh && \
     . /workspace/SDK/Utilities/Scripts/build-cube/una-version.sh \
       /workspace/Software/App/UnaWatch-CubeIDE/ && \
     /workspace/SDK/Utilities/Scripts/build-cube/build-cube.sh \
       /workspace/Software/App/UnaWatch-CubeIDE/'
```

The files above are written to `Exe/`. The build takes its version from git:

- With a release tag checked out, it is that release's version, such as `1.9.0`. If a release candidate and the final release are the same commit, it is the final release's version.
- After commits of your own, it is the nearest tag, the number of commits since it and your commit's hash, such as `1.9.0-2-4160d10`, then `-dirty` if you have uncommitted changes.

Commit your changes before you build. Changes made directly on a release tag may not show in the version, so the build can pass for the release.

Leave the version to the build: don't create tags of your own, which the build would use whatever their names, and don't set `BUILD_VERSION`. Crash reports are matched to releases by version, so a custom build with a release's version is mistaken for that release.

The build writes the version into `Software/App/UnaWatch-CubeIDE/.settings/org.eclipse.cdt.core.prefs` and rewrites `Software/App/UnaWatch-CubeIDE/.project`, and both count as changes; restore them with `git checkout -- Software/App/UnaWatch-CubeIDE/.settings Software/App/UnaWatch-CubeIDE/.project` before building again. That also discards your own changes to these files, such as a source file linked in `.project`, so commit those before you build.

A build of a release tag produces the same `.ota` as that release.

### Host unit tests

The kernel's unit tests run on your computer, without the watch. They need CMake and a C++17 compiler:

```bash
cmake -S Tests/Host -B build-host -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

## Installing on the watch

1. Charge the watch. The bootloader won't install an update when the battery is low.
2. Turn the watch off. Then hold the power button for 4 seconds as it turns on, until the bootloader menu appears.
3. Connect the watch to your computer with its USB cable. The watch shows "USB connected", and a drive appears on the computer.
4. Copy the `.ota` file to the root of that drive. To change the image the watch restores on a factory reset, also replace the `.gld` file already on the drive with the new one; the bootloader uses the first `.gld` it finds, so keep only one.
5. Eject the drive, then unplug the cable. The bootloader menu appears again.
6. Choose **Continue**. The watch installs the update, showing its progress, then starts the new kernel.

Every update has to be installed this way or through the UNA app; the bootloader accepts any version, including an older one.

## Repository layout

| Path | What it holds |
| --- | --- |
| `Software/App/UnaWatch-CubeIDE/` | The STM32CubeIDE project that builds the kernel |
| `Software/App/TouchGFX-GUI/` | The kernel's own screens (TouchGFX) |
| `Software/Libs/` | The kernel's source |
| `Software/ThirdParty/` | Third-party code, including `VendorLib/`: vendor code UNA compiles into a library because its source is not public |
| `Software/Utilities/Scripts/firmware_packer/` | Packs the build into `.ota`, `.gld` and `.hex` files |
| `SDK/` | The UNA SDK (submodule), which the kernel and apps share |
| `una-libs/` | The shared C library that the kernel and apps use, as source and as the prebuilt image the firmware ships with |
| `una-bootloader/` | The bootloader image and the update key; the bootloader's source is not included |
| `Tests/Host/` | Unit tests that run on a computer |

## Licence

UNA Watch Ltd's own code is under the MIT licence in [`LICENSE`](LICENSE). Third-party code, including the vendor library, is under its own terms: see [`THIRD-PARTY-LICENSES.md`](THIRD-PARTY-LICENSES.md).

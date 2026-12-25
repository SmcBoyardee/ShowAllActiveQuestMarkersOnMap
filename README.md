# Show All Active Quest Markers on Map

A mod for Oblivion Remastered (Steam, 1.512.105). It shows map markers for every quest you're on, not just the one you're tracking, and lets you see and switch quests without opening the journal.

To just play with the mod, download it from [Nexus Mods](https://www.nexusmods.com/oblivionremastered/mods/5886). This page is the source code.

## Features
**On the world map and local map**
- Markers for all your current quests.
- Hover over a marker to see the quest's name and a short objective.
- Click a marker to track that quest. Click it again to stop tracking it.
- The tracked quest's marker has a gold outline. You can choose another color, or make the whole marker bigger.
- Where markers overlap, the label lists the quests there (up to six) and each click moves on to the next one. Once you've been through them all, the next click stops tracking.

**While playing**
- The compass shows quest names next to the distance.
- Your other quests show on the compass as faint markers: all of them, or only the nearest few. Where several share a place, it shows one.
- Press `]` or `[` to switch to the next or previous quest that has a marker. Its name and objective pop up on the screen.
- When the tracked quest gets a new objective, that pops up too, once you've closed the game's own window about the quest or finished the conversation. If the objective is still the same, or the quest is completed, nothing extra appears.
- You can set each of those two pop-ups to show the name and objective, only the name, or nothing.
- Press `O` to see the tracked quest's name and objective again.

## Settings
Every feature can be turned on or off in `ShowAllActiveQuestMarkersOnMap.ini`, next to the plugin in `OblivionRemastered\Binaries\Win64\OBSE\Plugins`. The mod makes that file the first time the game starts with it. Restart the game after changing it.

When an update has new settings, the mod adds them to your file and renews its own explanations there. Your choices and your own notes stay. `GoldOutline`, from before 0.9.5, becomes `OutlineColor`. `ShowMessage` and `MessageObjective`, from before 0.9.6, become `QuestSwitchPopup`.

For the settings that are 1 or 0, `on`/`off`, `true`/`false` and `yes`/`no` work too. If the mod can't read a setting, it uses the default (or no key) and says so in its log.

| Setting | Default | What it does |
|---|---|---|
| `AllQuestsOnWorldMap` | 1 | Markers for all your quests on the world map |
| `AllQuestsOnLocalMap` | 1 | The same on the local map |
| `HoverLabels` | 1 | The quest's name when you hover over its marker |
| `HoverObjectives` | 1 | Its objective too, in that label |
| `ObjectiveTextSize` | 75 | Size of the text under the name in that label, in percent of the name's, 50 to 125 |
| `OutlineColor` | Gold | Color of the outline on the tracked quest's marker: Gold, Yellow, Orange, Red, Pink, Purple, Blue, Cyan, Green, Black, or a web color such as `FF8800`. None keeps the white one that every marker has |
| `TrackedMarkerSize` | 100 | Size of that marker in percent, 50 to 200. Try 115 or 135 to make it stand out more |
| `ClickToTrack` | 1 | Click a marker to track its quest |
| `ClickAgainToStop` | 1 | Click the tracked quest's marker again to stop tracking it. Where markers overlap, that's after you've been through them all |
| `OverlappingMarkers` | 1 | Where markers overlap, list those quests in the label and click through them |
| `QuestNames` | All | Quest names on the compass: All, Tracked (only the tracked quest's) or None |
| `OtherQuests` | 1 | Your other quests on the compass, faintly |
| `OtherQuestsOpacity` | 45 | How visible those are, 10 to 100 |
| `OtherQuestsLimit` | All | How many of those to show, the nearest first: a number, or All |
| `NextQuest`, `PreviousQuest` | `]`, `[` | Keys to switch quests, or None. The file lists the keys you can use |
| `ObjectiveKey` | `O` | Key to show the tracked quest's name and objective again, or None |
| `QuestSwitchPopup` | Full | What pops up when you switch quests with a key: Full (the quest's name and objective), Name (only its name) or None |
| `NewObjectivePopup` | Full | What pops up when the tracked quest gets a new objective: Full, Name or None. The game's own window or message about it always stays |

## Requirements
- [OBSE64](https://www.nexusmods.com/oblivionremastered/mods/282)
- [Address Library for OBSE Plugins](https://www.nexusmods.com/oblivionremastered/mods/4475)

On PC Game Pass, use [Breeveomm's port](https://github.com/AlexKnowlton313/oblivion-quest-markers) instead. OBSE64 doesn't support that version of the game, or the Epic one.

## Known limitations
- Each version of the mod works with one version of the game, for now 1.512.105. With any other, OBSE64 says the mod is incompatible and leaves it out, until there's an update.
- The short objectives are only in English. If the game is in another language, including through a fan translation, the mod shows the end of the journal entry instead.
- The mod is made for mouse and keyboard, and hasn't been tested with a controller. The labels and clicking on the map probably need a mouse. Steam Input may let you put the mod's keys on a controller, but that's untested too.
- Punctuation keys go by their place on a US keyboard, so `[` and `]` are the two keys to the right of P on any keyboard. `\` is the `#` key on a UK keyboard, which can also open the game's console, so it's best avoided there.
- It has only been tested together with other map and HUD mods. The game's own map and compass should work, because the mod uses the same parts of them.
- Another mod that changes how quest markers are made, clicked or shown on the compass, or how messages appear, may clash with this one.

## If something doesn't work
The mod writes a log each time the game starts:

`Documents\My Games\Oblivion Remastered\OBSE\Logs\ShowAllActiveQuestMarkersOnMap.log`

It starts with the versions of the mod, the game and OBSE64, then lists the settings and which features are on. Please include it when you report a problem on [Nexus Mods](https://www.nexusmods.com/oblivionremastered/mods/5886).

- **No log file:** OBSE64 didn't load the mod. Start the game with `obse64_loader.exe`, and check that Address Library is installed. If the mod works but there's no log, the game can't write to that folder.
- **The game closes as it starts, and Windows says it blocked changes:** OBSE64 needs the `Documents` folder. Allow `OblivionRemastered-Win64-Shipping.exe` under Controlled folder access in Windows Security.
- **A line with `[E]`:** something is off, and the line says what.

## Building it yourself
You need Windows, Git, Visual Studio 2022 Build Tools (C++) and [XMake](https://xmake.io) 3.0 or later. Use a short folder path, because long ones can make the build fail.

    git clone --recurse-submodules https://github.com/SmcBoyardee/ShowAllActiveQuestMarkersOnMap
    cd ShowAllActiveQuestMarkersOnMap
    xmake f -y -p windows -a x64 -m releasedbg
    xmake build -y

The result is `build/windows/x64/releasedbg/ShowAllActiveQuestMarkersOnMap.dll`.

`xmake test` checks the parts that work without the game, such as the settings file and the short objectives. GitHub builds the mod and runs those tests after every change.

The addresses and layouts that belong to one version of the game are in `src/Game.h`, so start there after a game update.

## Changing an objective
The short objectives are in `src/ShortObjectives.h`, one line per journal entry. The top of the file explains the parts of a line. Run `xmake test` after a change; it points out most slips.

## AI disclosure
The code and the objectives were written with AI (Claude).

## Credits
Built with [CommonLibOB64](https://github.com/libxse/commonlibob64) and started from its [plugin template](https://github.com/libxse/commonlibob64-template), both by the libxse team.

## License
GPL-3.0, with the exceptions in `EXCEPTIONS`. Other people's software in the mod is listed in `THIRD-PARTY-NOTICES.txt`.

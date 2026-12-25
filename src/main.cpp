// ShowAllActiveQuestMarkersOnMap: shows map markers for every current quest in Oblivion Remastered.
//
// The map screens call PlayerCharacter::GetQuestTargets() and draw one quest icon per entry.
// This plugin redirects those two calls (world map, local map) to a list of its own, and the
// compass's call too if any of the compass or key features are on. The player's own target list
// is never changed, so the game's quest logic behaves as before. The active quest changes only
// when the player clicks a quest marker or presses a key for it, through the function the
// journal uses.
//
// The other redirected calls name each icon after its quest, receive clicks on them (Hover.h),
// name the compass's markers (Compass.h), and show messages about the tracked quest (Message.h):
// which one a key switched to, and its objective when that changes or a key asks for it.
// They're all listed in Game.h. Every call is checked before it's redirected; if one isn't what we
// expect, only the features that need it stay off. See Settings.h for what can be turned off.

#include "Compass.h"
#include "Game.h"
#include "Hover.h"
#include "Log.h"
#include "Message.h"
#include "Settings.h"

extern "C"
{
	__declspec(dllimport) short __stdcall         GetAsyncKeyState(int);
	__declspec(dllimport) void* __stdcall         GetForegroundWindow();
	__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void*, unsigned long*);
	__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId();
}
#pragma comment(lib, "user32.lib")

namespace
{
	using Game::MapIcon;
	using Game::Node;
	using Game::ReadAt;
	using GetTargets_t = Node*(RE::PlayerCharacter*);
	using BuildTargets_t = void(RE::TESQuest*, Node*);

	void* TargetRef(void* a_target, bool a_resolve)
	{
		static REL::Relocation<void*(void*, bool)> get{ Game::kGetTargetRef };
		return get(a_target, a_resolve);
	}

	// Where something in the world is, the way the maps and the compass ask.
	const float* PositionOf(const void* a_object)
	{
		const auto functions = ReadAt<const void*>(a_object, 0);
		return ReadAt<const float* (*)(const void*)>(functions, Game::kPositionFunction)(a_object);
	}

	// ---- the maps: which quests they show

	struct MapQuest
	{
		Game::LoggedQuest logged;
		int               number{ 0 };  // ours for it, once its first marker is being made
	};

	// All of this is about the map that's being refreshed.
	std::vector<MapQuest>                        mapQuests;
	std::vector<void*>                           mapTargets;           // in the order they're drawn
	std::unordered_map<const void*, std::size_t> questOf;              // target -> its quest, in mapQuests
	const void*                                  drawing{ nullptr };   // the target whose marker is being made
	std::size_t                                  upcoming{ 0 };        // local map: the first of mapTargets it has yet to draw
	const void*                                  lookedUp{ nullptr };  // local map: the target it just looked up

	// Gives whether it all went as expected. a_own is the game's list of the active quest's targets.
	bool FindMapTargets(const RE::PlayerCharacter* a_player, const Node* a_own, std::string_view a_map, bool a_all)
	{
		static REL::Relocation<BuildTargets_t*> build{ Game::kBuildQuestTargets };
		static Node                             scratch{};  // filled and freed by the game's own function
		const auto                              start = std::chrono::steady_clock::now();

		// The active quest first, then every other quest with a journal entry if wanted.
		const auto active = a_player->activeQuest;
		const auto log = Game::ReadQuestLog(a_player);
		if (active) {
			mapQuests.push_back({ log.Of(active) });
		}
		for (const auto& logged : log.quests) {
			if (a_all && logged.quest != active) {
				mapQuests.push_back({ logged });
			}
		}
		Objective::tracked = Objective::Number(active);

		std::string details;
		for (std::size_t i = 0; i < mapQuests.size(); ++i) {
			const auto quest = mapQuests[i].logged.quest;
			if (quest->GetFormType() != RE::FormType::Quest) {
				REX::ERROR("journal entry doesn't lead to a quest; layout differs, using the game's own list");
				return false;
			}
			auto node = a_own;
			if (quest != active) {
				build(quest, &scratch);
				node = &scratch;
			}
			const auto before = mapTargets.size();
			for (; node && node->item; node = node->next) {
				if (questOf.try_emplace(node->item, i).second) {
					mapTargets.push_back(node->item);
				}
			}
			if (const auto found = mapTargets.size() - before; found || quest == active) {
				details += std::format("\n      {}{} stage {}: {} marker(s)", Game::IdOf(quest), quest == active ? " [active]" : "", quest->currentStage, found);
			}
		}

		static std::map<std::string, std::string, std::less<>> lastOf;
		auto&                                                  last = lastOf[std::string{ a_map }];
		if (details != last) {
			const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			REX::INFO("{}: {} journal entries, {} quests, {} markers, {:.1f} ms{}", a_map, log.entries, mapQuests.size(), mapTargets.size(), ms, details);
			last = std::move(details);
		}
		return true;
	}

	Node* MapTargets(RE::PlayerCharacter* a_player, const char* a_map, bool a_all)
	{
		static REL::Relocation<GetTargets_t*> original{ Game::kGetQuestTargets };
		const auto                            own = original(a_player);
		Node*                                 ours = nullptr;
		const auto                            clear = [] {
			mapQuests.clear();
			mapTargets.clear();
			questOf.clear();
		};
		clear();
		drawing = nullptr;
		upcoming = 0;
		lookedUp = nullptr;
		if (a_player) {
			Game::Contain(a_map, [&] {
				static Game::TargetList list;
				if (FindMapTargets(a_player, own, a_map, a_all)) {
					ours = list.Fill(mapTargets);
				}
			});
		}
		if (!ours) {
			clear();
			return own;
		}
		return ours;
	}

	Node* WorldMapTargets(RE::PlayerCharacter* a_player) { return MapTargets(a_player, "world map", Settings::worldMapQuests); }
	Node* LocalMapTargets(RE::PlayerCharacter* a_player) { return MapTargets(a_player, "local map", Settings::localMapQuests); }

	// ---- the maps: which target a marker is for

	void* WorldMapTargetRef(void* a_target, bool a_resolve)
	{
		drawing = a_target;
		return TargetRef(a_target, a_resolve);
	}

	// The local map looks up only targets in the same place as the player. For the others it goes
	// straight to the door, and several quests can share one door, so the door alone doesn't tell
	// which target is being drawn. The map draws them in order though, so keep our place in the list.
	void* LocalMapTargetRef(void* a_target, bool a_resolve)
	{
		lookedUp = a_target;
		return TargetRef(a_target, a_resolve);
	}

	const float* LocalMapPosition(const void* a_object)
	{
		const auto target = std::exchange(lookedUp, nullptr);
		drawing = nullptr;
		for (auto i = upcoming; i < mapTargets.size(); ++i) {
			if (target ? mapTargets[i] == target : ReadAt<const void*>(mapTargets[i], Game::kTargetDoor) == a_object) {
				drawing = mapTargets[i];
				upcoming = i + 1;
				break;
			}
		}
		return PositionOf(a_object);
	}

	// ---- the maps: name each quest marker after its quest, just before it's added

	void Label(MapIcon* a_icon)
	{
		const auto it = questOf.find(std::exchange(drawing, nullptr));
		if (!a_icon || it == questOf.end() || a_icon->type != Game::kQuestIcon || !a_icon->name.IsNew()) {
			return;
		}
		auto& [logged, number] = mapQuests[it->second];
		const auto title = Game::TitleOf(logged.quest);
		if (title.empty()) {
			return;
		}
		if (!number) {
			const bool objective = Settings::hoverLabels && Settings::hoverObjectives;
			number = objective ? Objective::Remember(logged.quest, Game::TextOf(logged)) : Objective::Number(logged.quest);
		}
		// Let the game allocate the text, since the game frees it.
		static REL::Relocation<void(Game::String*, const char*, std::size_t)> construct{ Game::kConstructString };
		a_icon->name = {};
		construct(&a_icon->name, title.data(), title.size());
		a_icon->rotation = static_cast<float>(number);  // quest icons don't use it, so it can carry which quest this is
		a_icon->hoverable = true;
		a_icon->fastTravelEnabled = false;
	}

	void* AddIcon(void* a_where, MapIcon* a_icon)
	{
		static REL::Relocation<void*(void*, MapIcon*)> original{ Game::kAddIcon };
		Game::Contain("a quest marker's title", [&] { Label(a_icon); });
		return original(a_where, a_icon);
	}

	void* GrowIcons(void* a_list, void* a_where, MapIcon* a_icon)
	{
		static REL::Relocation<void*(void*, void*, MapIcon*)> original{ Game::kGrowIcons };
		Game::Contain("a quest marker's title", [&] { Label(a_icon); });
		return original(a_list, a_where, a_icon);
	}

	// ---- the maps, interface side

	// The icons it's about to make widgets of, starting with the next one to be named
	thread_local const MapIcon* nextIcon{ nullptr };
	thread_local const MapIcon* lastIcon{ nullptr };

	void* ReceiveIcons(void* a_holder, std::int32_t, const Game::MapIcons* a_icons)
	{
		static REL::Relocation<void*(void*)> original{ Game::kGetViewModel };
		nextIcon = a_icons->first;
		lastIcon = a_icons->last;
		if (std::any_of(nextIcon, lastIcon, [](const MapIcon& a_icon) { return a_icon.type == Game::kQuestIcon; })) {
			Game::Contain("watching the map", [] { Hover::Install(); });
		}
		const auto screen = original(a_holder);
		Hover::mapScreen = static_cast<const UE::UObject*>(screen);  // a click is sent through it
		return screen;
	}

	// The interface names each icon widget after its label. Quest icons normally have none, so
	// they get unique names; keep it that way, or two targets of one quest would share a widget.
	void* NameIcon(void* a_name, const wchar_t* a_text, std::int32_t a_type)
	{
		static REL::Relocation<void*(void*, const wchar_t*, std::int32_t)> original{ Game::kMakeName };
		const auto                                                         icon = nextIcon != lastIcon ? nextIcon++ : nullptr;
		return original(a_name, icon && icon->type == Game::kQuestIcon ? L"" : a_text, a_type);
	}

	// ---- clicks, game side

	// Track the quest with this number of ours.
	void Track(void* a_menu, int a_number)
	{
		static REL::Relocation<void(RE::PlayerCharacter*, const void*)> setActive{ Game::kSetActiveQuest };
		static REL::Relocation<void(void*)>                             updatePanel{ Game::kUpdateQuestPanel };
		const auto                                                      player = RE::PlayerCharacter::GetSingleton();
		if (a_number == Hover::kStopTracking) {
			if (player && player->activeQuest) {
				setActive(player, nullptr);
			}
			REX::INFO("no quest is active now");
			return;
		}
		// Look for it in the log before reading anything of it; it may be another character's.
		const auto    wanted = Objective::Quest(a_number);
		RE::TESQuest* quest = nullptr;
		Game::EachEntry(player, [&](void*, RE::TESQuest* a_quest) { quest = a_quest == wanted ? a_quest : quest; });
		if (!quest || Game::IsCompleted(quest)) {
			Objective::tracked = Objective::Number(player ? player->activeQuest : nullptr);  // the map took the click for granted
			REX::ERROR("the clicked marker's quest isn't a current one; nothing changed");
			return;
		}
		if (player->activeQuest != quest) {
			setActive(player, quest);
			updatePanel(a_menu);
		}
		REX::INFO("active quest is now {}", Game::IdOf(quest));
	}

	// A quest was clicked, in the journal or on one of our markers.
	void ClickRow(void* a_menu, std::uint32_t a_row)
	{
		static REL::Relocation<void(void*, std::uint32_t)> original{ Game::kClickRow };
		const auto                                         number = static_cast<std::int64_t>(a_row) + 1 - Hover::kClickedQuest;  // the caller took one off
		if (number <= 0 || number > 0xFFFF) {
			original(a_menu, a_row);
			return;
		}
		Game::Contain("tracking the clicked quest", [&] { Track(a_menu, static_cast<int>(number)); });
	}

	// ---- the compass, and switching quests with a key

	struct HudQuest
	{
		RE::TESQuest*                         quest;
		std::vector<void*>                    targets;
		const void*                           cell{ nullptr };  // where the player was when these were looked up
		std::chrono::steady_clock::time_point when{};
	};
	std::vector<HudQuest> hudQuests;  // every current quest, in the quest log's order

	// Whether a quest's targets are still the ones we have. The game checks the tracked quest the
	// same way before every use; it's much quicker than looking them up again.
	bool IsUpToDate(const HudQuest& a_item)
	{
		static REL::Relocation<bool(const RE::TESQuest*, const Node*)> check{ Game::kTargetsUpToDate };
		static Game::TargetList                                        list;
		return check(a_item.quest, list.Fill(a_item.targets));
	}

	// Ten times a second, see which quests' targets have changed. Looking them up also finds the
	// doors that lead to them, which depend on where the player is and where the targets have
	// gone, so do that again in a new place and every few seconds. It takes a while; don't do
	// many at once.
	void RefreshHudQuests(const RE::PlayerCharacter* a_player)
	{
		using namespace std::chrono_literals;
		constexpr int                                kAtOnce = 3;
		static REL::Relocation<BuildTargets_t*>      build{ Game::kBuildQuestTargets };
		static Node                                  scratch{};  // filled and freed by the game's own function
		static std::chrono::steady_clock::time_point last{};
		const auto                                   now = std::chrono::steady_clock::now();
		if (now - last < 100ms) {
			return;
		}
		last = now;

		std::vector<HudQuest>           current;
		std::unordered_set<const void*> seen;
		Game::EachEntry(a_player, [&](void*, RE::TESQuest* a_quest) {
			if (!seen.insert(a_quest).second || a_quest->GetFormType() != RE::FormType::Quest || Game::IsCompleted(a_quest)) {
				return;
			}
			const auto known = std::ranges::find(hudQuests, a_quest, &HudQuest::quest);
			current.push_back(known != hudQuests.end() ? std::move(*known) : HudQuest{ a_quest });
		});
		hudQuests = std::move(current);

		const void* const cell = a_player->parentCell;
		const auto        lookUp = [&](HudQuest& a_item) {
			a_item.targets.clear();
			build(a_item.quest, &scratch);
			for (auto node = &scratch; node && node->item; node = node->next) {
				a_item.targets.push_back(node->item);
			}
			a_item.cell = cell;
			a_item.when = now;
		};
		std::vector<HudQuest*> outdated;
		for (auto& item : hudQuests) {
			if (!IsUpToDate(item)) {
				outdated.push_back(&item);
			}
		}
		// Whichever has waited the longest goes first, so that each gets its turn. Until then, don't
		// show the old ones.
		std::ranges::stable_sort(outdated, {}, &HudQuest::when);
		int left = kAtOnce;
		for (const auto item : outdated) {
			if (left) {
				lookUp(*item);
				--left;
			} else {
				item->targets.clear();
			}
		}
		// Then the ones that were looked up the longest ago.
		while (left--) {
			const auto oldest = std::ranges::min_element(hudQuests, {}, [&](const HudQuest& a_item) { return std::pair{ a_item.cell == cell, a_item.when }; });
			if (oldest == hudQuests.end() || (oldest->cell == cell && now - oldest->when < 5s)) {
				break;
			}
			lookUp(*oldest);
		}
	}

	// What the compass points at for this target: the door to it, or the target itself.
	const void* PlaceOf(void* a_target)
	{
		const auto door = ReadAt<const void*>(a_target, Game::kTargetDoor);
		return door ? door : TargetRef(a_target, true);
	}

	// A marker for a quest other than the tracked one
	struct Other
	{
		void*               target;
		const RE::TESQuest* quest;
		const void*         place;
	};

	// Leave out all but the nearest, if there are more than the limit. The rest keep their order.
	void KeepNearest(std::vector<Other>& a_others, const RE::PlayerCharacter* a_player)
	{
		const auto limit = static_cast<std::size_t>(Settings::compassOtherLimit);
		if (a_others.size() <= limit) {
			return;
		}
		constexpr float                            nowhere[3]{};
		const auto                                 player = PositionOf(a_player);
		const auto                                 here = player ? player : nowhere;
		std::vector<std::pair<float, std::size_t>> nearest;  // how far, which
		for (std::size_t i = 0; i < a_others.size(); ++i) {
			const auto place = PositionOf(a_others[i].place);
			const auto there = place ? place : nowhere;
			const auto x = there[0] - here[0];
			const auto y = there[1] - here[1];
			const auto z = there[2] - here[2];
			nearest.emplace_back(x * x + y * y + z * z, i);
		}
		std::ranges::sort(nearest);
		nearest.resize(limit);
		std::ranges::sort(nearest, {}, &std::pair<float, std::size_t>::second);
		std::vector<Other> kept;
		for (const auto& [distance, which] : nearest) {
			kept.push_back(a_others[which]);
		}
		a_others = std::move(kept);
	}

	bool IsGameInFront()
	{
		unsigned long process = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &process);
		return process == GetCurrentProcessId();
	}

	// Put the quest's name on the screen. Message.h adds its objective there.
	void Announce(const RE::PlayerCharacter* a_player, RE::TESQuest* a_quest, Message::Why a_why, std::string a_before = {})
	{
		static REL::Relocation<bool(const char*, float, const void*, const void*)> showMessage{ Game::kShowMessage };
		const auto                                                                 title = Game::TitleOf(a_quest);
		if (title.empty()) {
			return;
		}
		const auto number = Objective::Remember(a_quest, Game::TextOf(Game::ReadQuestLog(a_player).Of(a_quest)));
		Message::Expect({ .title = title, .quest = number, .why = a_why, .before = std::move(a_before) });
		showMessage(title.c_str(), 2.0f, nullptr, nullptr);
	}

	// Track the next or previous quest that has a marker.
	void SwitchQuest(RE::PlayerCharacter* a_player, int a_step)
	{
		std::vector<RE::TESQuest*> choices;
		for (const auto& item : hudQuests) {
			if (!item.targets.empty()) {
				choices.push_back(item.quest);
			}
		}
		if (choices.empty()) {
			return;
		}
		const auto size = static_cast<int>(choices.size());
		const auto it = std::ranges::find(choices, a_player->activeQuest);
		const auto at = it != choices.end() ? static_cast<int>(it - choices.begin()) + a_step : (a_step > 0 ? 0 : size - 1);
		const auto quest = choices[(at + size) % size];

		static REL::Relocation<void(RE::PlayerCharacter*, const void*)> setActive{ Game::kSetActiveQuest };
		if (a_player->activeQuest != quest) {
			setActive(a_player, quest);
		}
		Objective::tracked = Objective::Number(quest);
		if (Settings::switchPopup != Settings::Popup::kNone) {
			Announce(a_player, quest, Message::Why::kSwitched);
		}
		REX::INFO("key pressed; active quest is now {}", Game::IdOf(quest));
	}

	// ---- the tracked quest has a new objective

	using Clock = std::chrono::steady_clock;

	struct NewObjective
	{
		const RE::TESQuest* quest;
		std::string         before;   // its journal entry until then
		std::string         entry;    // and the new one
		Clock::time_point   waiting;  // since when nothing has got in the way of showing it
	};
	std::mutex                  newObjectiveLock;
	std::optional<NewObjective> newObjective;

	std::optional<NewObjective> TakeNewObjective()
	{
		const std::scoped_lock guard{ newObjectiveLock };
		return std::exchange(newObjective, std::nullopt);
	}

	void NoteNewObjective(const RE::PlayerCharacter* a_player, const RE::TESQuest* a_quest, std::string a_before)
	{
		const std::scoped_lock guard{ newObjectiveLock };
		const bool             waiting = newObjective && newObjective->quest == a_quest;
		if (a_quest != a_player->activeQuest || Game::IsCompleted(a_quest)) {
			if (waiting) {
				newObjective.reset();
			}
			return;
		}
		// Of several in a row, only the newest is shown, and only if it differs from the first.
		auto entry = Game::TextOf(Game::ReadQuestLog(a_player).Of(a_player->activeQuest));
		newObjective = NewObjective{ a_quest, waiting ? std::move(newObjective->before) : std::move(a_before), std::move(entry), Clock::now() };
	}

	// The game adds an entry to the journal, and opens its window about that or, in a conversation,
	// shows a message. If no quest was tracked, it also tracks a new one.
	bool AddLogEntry(RE::PlayerCharacter* a_player, void* a_entry)
	{
		static REL::Relocation<bool(RE::PlayerCharacter*, void*)> original{ Game::kAddLogEntry };
		RE::TESQuest*                                             quest = nullptr;
		std::string                                               before;
		Game::Contain("a quest's objective until now", [&] {
			const auto its = a_player && a_entry ? ReadAt<RE::TESQuest*>(a_entry, Game::kEntryQuest) : nullptr;
			before = its ? Game::TextOf(Game::ReadQuestLog(a_player).Of(its)) : "";
			quest = its;
		});
		const auto result = original(a_player, a_entry);
		if (quest) {
			Game::Contain("a quest's new objective", [&] { NoteNewObjective(a_player, quest, std::move(before)); });
		}
		return result;
	}

	// Whether the player is in the world, not in a menu or a conversation; also gives the game's
	// number for where they are.
	std::pair<bool, int> IsPlaying()
	{
		constexpr int kPlaying = 1;
		const auto    ui = RE::InterfaceManager::GetInstance(false, true);
		const int     mode = ui ? ui->menuMode : 0;
		return { mode == kPlaying, mode };
	}

	// Show it once the player has been back in the world for a moment and no other has come since.
	void ShowNewObjective(const RE::PlayerCharacter* a_player)
	{
		using namespace std::chrono_literals;
		static Clock::time_point last{};
		const auto               now = Clock::now();
		const bool               interrupted = now - std::exchange(last, now) > 500ms;  // it isn't asked for behind some menus and while loading
		{
			const std::scoped_lock guard{ newObjectiveLock };
			if (!newObjective) {
				return;
			}
			if (interrupted || !IsPlaying().first) {
				newObjective->waiting = now;
			}
			if (now - newObjective->waiting < 1s) {
				return;
			}
		}
		auto       ready = TakeNewObjective();
		const auto quest = a_player->activeQuest;
		if (!ready || !quest || quest != ready->quest || Game::IsCompleted(quest)) {
			return;
		}
		// If it has another entry by now, another save was loaded.
		if (Game::TextOf(Game::ReadQuestLog(a_player).Of(quest)) == ready->entry) {
			Announce(a_player, quest, Message::Why::kChanged, std::move(ready->before));
			REX::INFO("{} has a new journal entry, stage {}", Game::IdOf(quest), quest->currentStage);
		}
	}

	// ---- keys

	void ShowObjective(const RE::PlayerCharacter* a_player)
	{
		const auto quest = a_player->activeQuest;
		if (!quest) {
			REX::INFO("objective key pressed, but no quest is active");
			return;
		}
		TakeNewObjective();  // this shows it
		Announce(a_player, quest, Message::Why::kAsked);
	}

	void CheckKeys(RE::PlayerCharacter* a_player)
	{
		static bool nextWasDown = false;
		static bool previousWasDown = false;
		static bool objectiveWasDown = false;
		const auto  pressed = [](int a_key, bool& a_wasDown) {
			const bool down = a_key && (GetAsyncKeyState(a_key) & 0x8000) != 0;
			return !std::exchange(a_wasDown, down) && down;
		};
		const bool next = pressed(Settings::nextQuestKey, nextWasDown);
		const bool previous = pressed(Settings::previousQuestKey, previousWasDown);
		const bool objective = pressed(Settings::objectiveKey, objectiveWasDown);
		if ((!next && !previous && !objective) || !IsGameInFront()) {
			return;
		}
		if (const auto [playing, mode] = IsPlaying(); !playing) {
			REX::INFO("quest key ignored in a menu (mode {})", mode);
			return;
		}
		if (next || previous) {
			SwitchQuest(a_player, next ? 1 : -1);
		} else {
			ShowObjective(a_player);
		}
	}

	// The HUD numbers the markers in the list's order, leaving out targets that aren't anywhere, so
	// leave those out here, and note which quest each number stands for.
	Node* CompassTargets(const RE::PlayerCharacter* a_player, Node* a_own)
	{
		static Game::TargetList  list;
		Compass::Shown           shown;
		std::vector<void*>       targets;
		std::vector<const void*> places;
		const auto               add = [&](void* a_target, const RE::TESQuest* a_quest) {
			targets.push_back(a_target);
			shown.titles.push_back(a_quest == a_player->activeQuest || Settings::compassOtherNames ? Game::TitleOf(a_quest) : "");
		};
		for (auto node = a_own; node && node->item; node = node->next) {
			if (const auto place = PlaceOf(node->item)) {
				places.push_back(place);
				add(node->item, a_player->activeQuest);
			}
		}
		shown.tracked = targets.size();
		if (!Settings::compassOtherQuests) {
			Compass::Show(std::move(shown));
			return a_own;
		}

		// Of several quests in one place only one name fits; the tracked quest comes first.
		std::vector<Other> others;
		for (const auto& item : hudQuests) {
			if (item.quest == a_player->activeQuest) {
				continue;
			}
			for (const auto target : item.targets) {
				const auto place = PlaceOf(target);
				if (place && std::ranges::find(places, place) == places.end()) {
					places.push_back(place);
					others.push_back({ target, item.quest, place });
				}
			}
		}
		KeepNearest(others, a_player);
		for (const auto& other : others) {
			add(other.target, other.quest);
		}
		Compass::Show(std::move(shown));
		return list.Fill(targets);
	}

	// The HUD asks for the active quest's targets to put them on the compass.
	Node* HudTargets(RE::PlayerCharacter* a_player)
	{
		static REL::Relocation<GetTargets_t*> original{ Game::kGetQuestTargets };
		if (!a_player) {
			return original(a_player);
		}
		if (Settings::nextQuestKey || Settings::previousQuestKey || Settings::compassOtherQuests) {
			Game::Contain("keeping up with the quests", [&] { RefreshHudQuests(a_player); });
		}
		if (Settings::nextQuestKey || Settings::previousQuestKey || Settings::objectiveKey) {
			Game::Contain("the keys", [&] { CheckKeys(a_player); });
		}
		if (Settings::objectivePopup != Settings::Popup::kNone) {
			Game::Contain("showing a new objective", [&] { ShowNewObjective(a_player); });
		}
		auto list = original(a_player);
		if (Settings::compassNames || Settings::compassOtherQuests) {
			Game::Contain("the compass's quests", [&] { list = CompassTargets(a_player, list); });
		}
		return list;
	}
}

namespace
{
	// These turn off the settings they can't provide, so what's left on is what works.
	void InstallCompass()
	{
		if (!Settings::compassNames && !Settings::compassOtherQuests && !Settings::nextQuestKey && !Settings::previousQuestKey && !Settings::objectiveKey && Settings::objectivePopup == Settings::Popup::kNone) {
			return;  // nothing here is wanted, so leave the compass alone
		}
		if (!Game::AreExpected({ Game::kHudTargets, Game::kSetMarkersConvert, Game::kSetMarkersAsyncConvert })) {
			REX::ERROR("compass code differs; it won't show quest names or other quests, the keys won't work, and new objectives won't be shown");
			Settings::compassNames = false;
			Settings::compassOtherQuests = false;
			Settings::nextQuestKey = 0;
			Settings::previousQuestKey = 0;
			Settings::objectiveKey = 0;
			Settings::objectivePopup = Settings::Popup::kNone;
			return;
		}
		if (Settings::compassOtherQuests && !Game::kReceiveMarkersPrepare.IsExpected()) {
			REX::ERROR("compass code differs; other quests won't be shown on it");
			Settings::compassOtherQuests = false;
		}
		Game::kHudTargets.Redirect(HudTargets);
		if (Settings::compassOtherQuests) {
			Game::kReceiveMarkersPrepare.Redirect(Compass::Prepare);
		}
		if (Settings::compassNames) {
			Game::kSetMarkersConvert.Redirect(Compass::ConvertMarkers);
			Game::kSetMarkersAsyncConvert.Redirect(Compass::ConvertMarkers);
		}
	}

	void InstallMessages()
	{
		if (!Settings::nextQuestKey && !Settings::previousQuestKey) {
			Settings::switchPopup = Settings::Popup::kNone;
		}
		if (Settings::objectivePopup != Settings::Popup::kNone && !Game::kReachStageAddEntry.IsExpected()) {
			REX::ERROR("journal code differs; new objectives won't be shown");
			Settings::objectivePopup = Settings::Popup::kNone;
		}
		if (Settings::switchPopup == Settings::Popup::kNone && !Settings::objectiveKey && Settings::objectivePopup == Settings::Popup::kNone) {
			return;
		}
		if (!Game::AreExpected({ Game::kReceiveMessageAdd, Game::kStartMessageTimer })) {
			REX::ERROR("message code differs; quest switches show one after another, without the objective, and the objective key and new objectives are off");
			Settings::objectiveKey = 0;
			Settings::objectivePopup = Settings::Popup::kNone;
			return;
		}
		if (Settings::objectivePopup != Settings::Popup::kNone) {
			Game::kReachStageAddEntry.Redirect(AddLogEntry);
		}
		Game::kReceiveMessageAdd.Redirect(Message::Add);
		Game::kStartMessageTimer.Redirect(Message::SetTimer);
	}

	struct MapParts
	{
		bool markers{ false };
		bool worldTitles{ false };
		bool localTitles{ false };
		bool clicks{ false };
	};

	MapParts InstallMap()
	{
		MapParts   parts;
		const bool icons = Settings::hoverLabels || Settings::clickToTrack || Settings::outline || Settings::trackedSize != 100;
		if (!Game::AreExpected({ Game::kWorldMapTargets, Game::kLocalMapTargets })) {
			REX::ERROR("the map code differs; the maps stay as the game made them");
			return parts;
		}
		if (icons || Settings::worldMapQuests) {
			Game::kWorldMapTargets.Redirect(WorldMapTargets);
		}
		if (icons || Settings::localMapQuests) {
			Game::kLocalMapTargets.Redirect(LocalMapTargets);
		}
		parts.markers = true;
		if (!icons) {
			return parts;  // nothing about the markers themselves is wanted, so leave them alone
		}

		if (!Game::AreExpected({ Game::kReceiveIconsScreen, Game::kReceiveIconsName, Game::kWorldMapTargetRef, Game::kWorldMapAddIcon, Game::kWorldMapGrowIcons })) {
			REX::ERROR("icon code differs; markers will show without titles, and can't be clicked");
			return parts;
		}
		Game::kReceiveIconsScreen.Redirect(ReceiveIcons);
		Game::kReceiveIconsName.Redirect(NameIcon);
		Game::kWorldMapTargetRef.Redirect(WorldMapTargetRef);
		Game::kWorldMapAddIcon.Redirect(AddIcon);
		Game::kWorldMapGrowIcons.Redirect(GrowIcons);
		parts.worldTitles = true;

		if (Settings::clickToTrack && Game::kQuestClickedRow.IsExpected()) {
			Game::kQuestClickedRow.Redirect(ClickRow);
			Hover::clickable = true;
			parts.clicks = true;
		} else if (Settings::clickToTrack) {
			REX::ERROR("quest click code differs; markers can't be clicked");
		}

		if (!Game::PositionCall::IsExpected() || !Game::AreExpected({ Game::kLocalMapTargetRef, Game::kLocalMapAddIcon, Game::kLocalMapGrowIcons })) {
			REX::ERROR("local map code differs; its markers will show without titles, and can't be clicked");
			return parts;
		}
		Game::kLocalMapTargetRef.Redirect(LocalMapTargetRef);
		Game::PositionCall::Redirect(LocalMapPosition);
		Game::kLocalMapAddIcon.Redirect(AddIcon);
		Game::kLocalMapGrowIcons.Redirect(GrowIcons);
		parts.localTitles = true;
		return parts;
	}
}

OBSE_PLUGIN_LOAD(const OBSE::LoadInterface* a_obse)
{
	Log::Open(a_obse->GetSaveFolderName());
	OBSE::Init(a_obse, { .log = false, .trampoline = true, .trampolineSize = 512 });
	REX::INFO("{} v{}", OBSE::GetPluginName(), OBSE::GetPluginVersion());

	// Before anything looks up an address: Address Library ends the game over one it doesn't know.
	const auto version = REX::FModule::GetExecutingModule().GetFileVersion();
	REX::INFO("game version {}, OBSE64 {}", version.string(), OBSE::GetOBSEVersion().string());
	if (version != Game::kVersion) {
		REX::ERROR("this version of the mod only works with game version {}, so it's off; look for an update on its Nexus page", Game::kVersion.string());
		return true;
	}

	Game::Contain("reading the settings", [] { Settings::Load(); });
	InstallCompass();
	InstallMessages();
	const auto map = InstallMap();

	const auto on = [](bool a_on) { return a_on ? "on" : "off"; };
	REX::INFO("ready: all quests on the world map {}, on the local map {}; titles on the world map {}, on the local map {}; clicks {}",
		on(map.markers && Settings::worldMapQuests), on(map.markers && Settings::localMapQuests), on(map.worldTitles && Settings::hoverLabels), on(map.localTitles && Settings::hoverLabels), on(map.clicks));
	REX::INFO("ready: compass names {}, other quests {}; keys to switch quests {}, objective key {}; pop-up on switching {}, on a new objective {}",
		on(Settings::compassNames), on(Settings::compassOtherQuests), on(Settings::nextQuestKey || Settings::previousQuestKey), on(Settings::objectiveKey), Settings::NameOf(Settings::switchPopup), Settings::NameOf(Settings::objectivePopup));
	return true;
}

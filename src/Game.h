#pragma once

// Everything that belongs to one version of the game: where its functions are, which calls in them
// this mod redirects, and how its objects are laid out. After a game update, check all of this
// again, and change kVersion last. The names of widgets and their functions aren't here; those are
// looked up while the game runs (see Engine.h), and what needs one that's missing stays off.

#include "UE/F/FText.h"

namespace Game
{
	// Don't use OBSE::RUNTIME_LATEST for this: it changes when the library is updated, whether or
	// not anything here was checked.
	constexpr REL::Version kVersion{ 1, 512, 105, 0 };

	// ---- functions, by their Address Library IDs

	// Quests
	constexpr REL::ID kGetQuestTargets{ 406821 };    // (player): the active quest's list of targets, or null
	constexpr REL::ID kBuildQuestTargets{ 409287 };  // (quest, list): clears the list, then fills it with the quest's valid targets
	constexpr REL::ID kTargetsUpToDate{ 409288 };    // (quest, list): whether it still has exactly those
	constexpr REL::ID kGetTargetRef{ 409243 };       // (target, resolve): the object or person it points at
	constexpr REL::ID kGetLogText{ 409234 };         // (journal entry, quest): its text, or the key of it
	constexpr REL::ID kSetActiveQuest{ 406946 };     // (player, quest)
	constexpr REL::ID kReachStage{ 409239 };         // a quest has come to a stage; adds the journal entries for it
	constexpr REL::ID kAddLogEntry{ 406748 };        // (player, journal entry): adds it and says so. Not used when a save is loaded.

	// The map menu, game side
	constexpr REL::ID kRefreshWorldMap{ 404996 };
	constexpr REL::ID kRefreshLocalMap{ 404993 };
	constexpr REL::ID kAddIcon{ 404904 };           // (where, icon): puts a finished icon in the list
	constexpr REL::ID kGrowIcons{ 404894 };         // (list, where, icon): the same when the list has to grow
	constexpr REL::ID kConstructString{ 135224 };   // (string, text, length): a std::string with the game's allocator
	constexpr REL::ID kQuestClicked{ 405134 };      // receives a click on a quest in the journal
	constexpr REL::ID kClickRow{ 404946 };          // (menu, row in the journal's list)
	constexpr REL::ID kUpdateQuestPanel{ 404981 };  // (menu): the active quest shown on the map
	constexpr REL::ID kShowMessage{ 405109 };       // (text, seconds, picture, sound)

	// The map menu, interface side
	constexpr REL::ID kReceiveIcons{ 304048 };  // (holder, page, icons): turns them into widgets' properties
	constexpr REL::ID kGetViewModel{ 106040 };  // (holder)
	constexpr REL::ID kMakeName{ 112051 };      // FName(text, find type)
	constexpr REL::ID kTranslate{ 308066 };     // (FText, std::string): constructs it from a key or text, as every menu does

	// The compass
	constexpr REL::ID kUpdateHud{ 409487 };
	constexpr REL::ID kSetMarkers{ 310428 };
	constexpr REL::ID kSetMarkersAsync{ 310429 };
	constexpr REL::ID kConvertMarkers{ 310431 };  // (hud, from, to): the game's markers -> the compass widget's
	constexpr REL::ID kReceiveMarkers{ 304573 };  // interface side, on its main thread
	constexpr REL::ID kPrepareMarkers{ 310430 };  // (hud)

	// Messages on the screen
	constexpr REL::ID kReceiveMessage{ 304281 };  // interface side, on its main thread
	constexpr REL::ID kAddMessage{ 309753 };      // (messages, message): puts it in the queue
	constexpr REL::ID kPresentMessage{ 310623 };  // (messages, message): puts it on the screen
	constexpr REL::ID kStartMessageTime{ 309931 };
	constexpr REL::ID kSetTimer{ 241821 };        // (timers, handle, callback, seconds, repeat, first)

	// ---- the calls this mod redirects

	struct Call
	{
		REL::ID     in;
		std::size_t at;
		REL::ID     to;  // where it leads in the game

		bool IsExpected() const
		{
			const auto address = in.address() + at;
			const auto code = reinterpret_cast<const std::uint8_t*>(address);
			return code[0] == 0xE8 && address + 5 + *reinterpret_cast<const std::int32_t*>(code + 1) == to.address();
		}

		template <class F>
		void Redirect(F* a_ours) const
		{
			REL::Relocation<std::uintptr_t>{ in.address() + at }.write_call<5>(a_ours);
		}
	};

	// Check all the calls a feature needs before redirecting the first.
	inline bool AreExpected(std::initializer_list<Call> a_calls)
	{
		return std::ranges::all_of(a_calls, &Call::IsExpected);
	}

	constexpr Call kWorldMapTargets{ kRefreshWorldMap, 0xC40, kGetQuestTargets };
	constexpr Call kWorldMapTargetRef{ kRefreshWorldMap, 0xC7F, kGetTargetRef };  // in the loop: looks up the target being drawn
	constexpr Call kWorldMapAddIcon{ kRefreshWorldMap, 0x1056, kAddIcon };
	constexpr Call kWorldMapGrowIcons{ kRefreshWorldMap, 0x1073, kGrowIcons };

	constexpr Call kLocalMapTargets{ kRefreshLocalMap, 0x8E5, kGetQuestTargets };
	constexpr Call kLocalMapTargetRef{ kRefreshLocalMap, 0x920, kGetTargetRef };  // skipped for a target behind a door
	constexpr Call kLocalMapAddIcon{ kRefreshLocalMap, 0xA71, kAddIcon };
	constexpr Call kLocalMapGrowIcons{ kRefreshLocalMap, 0xA8E, kGrowIcons };

	// In the local map's loop, just after that: asks the target, or the door to it, where it is.
	struct PositionCall
	{
		static constexpr std::array<std::uint8_t, 6> kCode{ 0xFF, 0x92, 0x18, 0x03, 0x00, 0x00 };  // call [rdx+318h]

		static std::uintptr_t Address() { return kRefreshLocalMap.address() + 0x937; }

		static bool IsExpected() { return std::memcmp(reinterpret_cast<const void*>(Address()), kCode.data(), kCode.size()) == 0; }

		template <class F>
		static void Redirect(F* a_ours)
		{
			REL::Relocation<std::uintptr_t>{ Address() }.write_call<6>(a_ours);
		}
	};
	constexpr std::size_t kPositionFunction = 0x318;  // in the virtual table of everything in the world

	constexpr Call kQuestClickedRow{ kQuestClicked, 0x52, kClickRow };
	constexpr Call kReceiveIconsScreen{ kReceiveIcons, 0x2A, kGetViewModel };  // the first thing it does, with its own arguments still in place
	constexpr Call kReceiveIconsName{ kReceiveIcons, 0x14C, kMakeName };       // once for each icon, in their order

	constexpr Call kHudTargets{ kUpdateHud, 0x98C, kGetQuestTargets };
	constexpr Call kSetMarkersConvert{ kSetMarkers, 0x2D, kConvertMarkers };
	constexpr Call kSetMarkersAsyncConvert{ kSetMarkersAsync, 0xAA, kConvertMarkers };
	constexpr Call kReceiveMarkersPrepare{ kReceiveMarkers, 0x7E, kPrepareMarkers };

	constexpr Call kReachStageAddEntry{ kReachStage, 0x12E, kAddLogEntry };

	constexpr Call kReceiveMessageAdd{ kReceiveMessage, 0x176, kAddMessage };
	constexpr Call kStartMessageTimer{ kStartMessageTime, 0xE8, kSetTimer };

	// ---- layouts

	constexpr std::size_t  kQuestTitle = 0x68;
	constexpr std::size_t  kQuestFlags = 0x78;
	constexpr std::uint8_t kQuestCompleted = 2;
	constexpr std::size_t  kTargetDoor = 0x20;  // TESQuestTarget -> the door that leads to it
	constexpr std::size_t  kEntryQuest = 0xB0;  // TESQuestStageItem -> its TESQuest
	constexpr std::size_t  kEntryDate = 0xA8;   // -> day of the year, year; null if not in the journal

	// The messages' view model
	constexpr std::size_t kMessageQueue = 0x140;  // the first is on screen
	constexpr std::size_t kMessageTimeOver = 0x151;
	constexpr std::size_t kTimerOwner = 0x48;  // in the timer's callback: the view model

	// Unreal Engine 5.3
	constexpr std::size_t kPropertyLink = 0x70;    // UStruct -> its first property
	constexpr std::size_t kPropertiesSize = 0x58;  // UStruct
	constexpr std::size_t kPropertyName = 0x20;    // FProperty
	constexpr std::size_t kPropertySize = 0x34;
	constexpr std::size_t kPropertyOffset = 0x44;
	constexpr std::size_t kPropertyNext = 0x48;
	constexpr std::size_t kPropertyStruct = 0x70;  // FStructProperty -> its UStruct

	struct String  // std::string, owned by the game
	{
		std::uint64_t text[2];
		std::uint64_t size;
		std::uint64_t capacity;

		bool IsNew() const { return size == 0 && capacity == 15; }
	};

	struct MapIcon  // as the game side hands it to the map screen
	{
		float        x, y;               // 00
		String       name;               // 08
		std::int32_t type;               // 28
		bool         fastTravelEnabled;  // 2C
		std::int32_t depth;              // 30
		bool         hoverable;          // 34
		bool         throughDoor;        // 35
		float        rotation;           // 38
		String       address;            // 40 empty means clicks are ignored
	};
	static_assert(sizeof(MapIcon) == 0x60);
	static_assert(offsetof(MapIcon, hoverable) == 0x34);
	static_assert(offsetof(MapIcon, address) == 0x40);
	constexpr std::int32_t kQuestIcon = 13;

	struct MapIcons  // std::vector
	{
		const MapIcon* first;
		const MapIcon* last;
		const MapIcon* end;
	};

	struct CompassMarker  // FCompassIconMarker
	{
		UE::FString name;           // 00 internal: "quest_1", "player_target_2", or a place
		UE::FText   localisedName;  // 10 what the player sees
		std::byte   rest[0x18];     // 28 angle, distance, type...
	};
	static_assert(sizeof(CompassMarker) == 0x40);
	static_assert(offsetof(CompassMarker, localisedName) == 0x10);

	struct Notice  // FLegacyNotificationProperties
	{
		UE::FText text;     // 00
		float     seconds;  // 18
		void*     icon;     // 20
		bool      isQuest;  // 28
	};
	static_assert(sizeof(Notice) == 0x30);

	struct Node  // BSSimpleList
	{
		void* item;
		Node* next;
	};
	static_assert(sizeof(Node) == sizeof(RE::BSSimpleList<void*>));

	template <class T>
	T ReadAt(const void* a_base, std::size_t a_offset)
	{
		return *reinterpret_cast<const T*>(static_cast<const std::byte*>(a_base) + a_offset);
	}

	// A list of targets in the game's form. The game keeps a pointer to it, so nothing in it ever
	// moves or is freed; it only grows.
	class TargetList
	{
	public:
		Node* Fill(const std::vector<void*>& a_targets)
		{
			while (nodes.size() < a_targets.size()) {
				nodes.emplace_back();
			}
			nodes[0] = {};
			for (std::size_t i = 0; i < a_targets.size(); ++i) {
				nodes[i] = { a_targets[i], i + 1 < a_targets.size() ? &nodes[i + 1] : nullptr };
			}
			return &nodes[0];
		}

	private:
		std::deque<Node> nodes{ Node{} };
	};

	// ---- quests

	inline std::string TitleOf(const RE::TESQuest* a_quest)
	{
		const auto title = a_quest ? ReadAt<const char*>(a_quest, kQuestTitle) : nullptr;
		return title ? title : "";
	}

	// Its name in the game's files, for the log.
	inline const char* IdOf(const RE::TESQuest* a_quest)
	{
		const auto id = ReadAt<const char*>(a_quest, offsetof(RE::TESQuest, formEditorID));
		return id ? id : "?";
	}

	inline bool IsCompleted(const RE::TESQuest* a_quest)
	{
		return ReadAt<std::uint8_t>(a_quest, kQuestFlags) & kQuestCompleted;
	}

	// Calls a_see(entry, its quest) for each entry in the quest log. Gives how many there are.
	template <class F>
	std::size_t EachEntry(const RE::PlayerCharacter* a_player, F a_see)
	{
		constexpr std::size_t kMost = 4000;  // in case it ever leads back to itself
		std::size_t           count = 0;
		for (auto node = a_player ? reinterpret_cast<const Node*>(&a_player->listQuestLog) : nullptr; node && count < kMost; node = node->next, ++count) {
			if (const auto quest = node->item ? ReadAt<RE::TESQuest*>(node->item, kEntryQuest) : nullptr) {
				a_see(node->item, quest);
			}
		}
		return count;
	}

	// A quest in the log, with its newest journal entry.
	struct LoggedQuest
	{
		RE::TESQuest* quest;
		void*         entry{ nullptr };
		int           date{ -1 };
	};

	struct QuestLog
	{
		std::vector<LoggedQuest> quests;  // each once, in the log's order
		std::size_t              entries{ 0 };

		// Without an entry if it isn't in there.
		LoggedQuest Of(RE::TESQuest* a_quest) const
		{
			const auto it = std::ranges::find(quests, a_quest, &LoggedQuest::quest);
			return it != quests.end() ? *it : LoggedQuest{ a_quest };
		}
	};

	inline QuestLog ReadQuestLog(const RE::PlayerCharacter* a_player)
	{
		QuestLog                                     log;
		std::unordered_map<const void*, std::size_t> places;
		log.entries = EachEntry(a_player, [&](void* a_entry, RE::TESQuest* a_quest) {
			const auto [place, isNew] = places.try_emplace(a_quest, log.quests.size());
			if (isNew) {
				log.quests.push_back({ a_quest });
			}
			// The game puts new entries first. Go by date in case that changes.
			if (const auto when = ReadAt<const std::uint16_t*>(a_entry, kEntryDate)) {
				auto&      newest = log.quests[place->second];
				const auto date = when[1] * 1000 + when[0];
				if (date > newest.date) {
					newest.entry = a_entry;
					newest.date = date;
				}
			}
		});
		return log;
	}

	// The text of its newest journal entry, or the key of it.
	inline std::string TextOf(const LoggedQuest& a_quest)
	{
		static REL::Relocation<const char*(void*, RE::TESQuest*)> getText{ kGetLogText };
		const auto                                                text = a_quest.entry ? getText(a_quest.entry, a_quest.quest) : nullptr;
		return text ? text : "";
	}

	// ---- errors

	// The game isn't made for C++ errors, such as running out of memory, so none may leave a function
	// that it calls. Each of those does its extra work in here, and carries on as the game would
	// without it if that fails. The first problem in each place is logged.
	template <class F>
	void Contain(const char* a_what, F a_work) noexcept
	{
		try {
			try {
				a_work();
			} catch (const std::exception& error) {
				static std::atomic<bool> logged{ false };  // one for each place, because each has its own F
				if (!logged.exchange(true)) {
					REX::ERROR("{} went wrong: {}", a_what, error.what());
				}
			}
		} catch (...) {
			// not even logging it worked
		}
	}
}

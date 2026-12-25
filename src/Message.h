#pragma once

// The messages about the tracked quest: which one a key press switched to, that it has a new
// objective, or what the objective was again.
//
// The game shows its messages one after another, each for a few seconds, so switching quickly
// would leave a long line of them. This lets a new message of ours take the place of the last
// one, on screen or still waiting, and adds the quest's objective if that's wanted. The game's own messages keep
// their place and their time.

#include "UE/T/TArray.h"

#include "Engine.h"
#include "Objective.h"
#include "Settings.h"

namespace Message
{
	using Game::Notice;

	// How long ours stay: long enough to read the objective. It's always half seconds and a tiny bit
	// more, to know them by.
	constexpr float kTinyBit = 1.0f / 1024.0f;

	inline float SecondsFor(std::wstring_view a_objective)
	{
		constexpr float kPerSecond = 17.0f;  // characters; as for subtitles
		const auto      seconds = 1.5f + static_cast<float>(Objective::Width(a_objective)) / kPerSecond;
		return std::ceil(std::clamp(seconds, 3.5f, 9.0f) * 2.0f) / 2.0f + kTinyBit;
	}

	inline bool IsOurs(float a_seconds)
	{
		return std::fmod(a_seconds, 0.5f) == kTinyBit;
	}

	enum class Why
	{
		kSwitched,
		kChanged,
		kAsked
	};

	struct Expected
	{
		std::string title;  // a key or text
		int         quest;
		Why         why;
		std::string before;  // if its objective may have changed: the journal entry it had

		std::chrono::steady_clock::time_point sent{ std::chrono::steady_clock::now() };
	};
	inline std::mutex            lock;
	inline std::deque<Expected> expected;

	// Game side, just before sending the quest's title as a message.
	inline void Expect(Expected a_expected)
	{
		const std::scoped_lock guard{ lock };
		expected.push_back(std::move(a_expected));
		if (expected.size() > 16) {
			expected.pop_front();
		}
	}

	// Forget those the game never showed. Call with the lock held.
	inline void DropOld()
	{
		using namespace std::chrono_literals;
		while (!expected.empty() && std::chrono::steady_clock::now() - expected.front().sent > 10s) {
			expected.pop_front();
		}
	}

	// What we know about a message, if we sent it.
	inline std::optional<Expected> Find(const std::wstring& a_text)
	{
		const std::scoped_lock guard{ lock };
		DropOld();
		for (auto it = expected.begin(); it != expected.end(); ++it) {
			if (Objective::Translate(it->title) == a_text) {
				auto found = std::move(*it);
				expected.erase(expected.begin(), it + 1);
				return found;
			}
		}
		return std::nullopt;
	}

	// The message box breaks lines by itself, but not always at the same width. Break them here
	// instead, the same as on the map, and keep the box from doing it: it can't at these spaces.
	inline std::wstring Lines(const std::wstring& a_objective)
	{
		auto text = Objective::Wrap(a_objective);
		std::ranges::replace(text, L' ', L'\xA0');
		return text;
	}

	inline void Replace(UE::FText& a_text, const UE::FText& a_with)
	{
		std::destroy_at(&a_text);
		std::construct_at(&a_text, a_with);
	}

	// Gives whether there's nothing left to do: it has taken the place of one that was there, or
	// has nothing new to say.
	inline bool Handle(std::byte* a_messages, Notice* a_notice)
	{
		static REL::Relocation<void(void*, Notice*)> present{ Game::kPresentMessage };
		const auto                                   title = Engine::ToString(a_notice->text);
		const auto                                   ours = title.empty() ? std::nullopt : Find(title);
		if (!ours) {
			return false;  // one of the game's own
		}

		using Settings::Popup;
		const auto popup = ours->why == Why::kSwitched ? Settings::switchPopup : ours->why == Why::kChanged ? Settings::objectivePopup : Popup::kFull;
		auto       objective = popup == Popup::kFull || ours->why == Why::kChanged ? Objective::Text(ours->quest) : std::wstring{};
		if (ours->why == Why::kChanged && (objective.empty() || objective == Objective::TextFor(ours->before))) {
			REX::INFO("message: the journal has a new entry, but the objective {}", objective.empty() ? "is empty" : "is still the same");
			return true;
		}
		if (popup != Popup::kFull) {
			objective.clear();
		}
		if (!objective.empty()) {
			Replace(a_notice->text, UE::FText::FromString(UE::FString{ (title + L"\n" + Lines(objective)).c_str() }));
		}
		a_notice->seconds = SecondsFor(objective);

		static std::array<bool, 3> logged{};
		if (!std::exchange(logged[static_cast<std::size_t>(ours->why)], true)) {
			const auto what = ours->why == Why::kSwitched ? "a quest switch" : ours->why == Why::kChanged ? "a new objective" : "the objective again";
			REX::INFO("message: {}, objective {} characters, {:.1f} seconds", what, objective.size(), a_notice->seconds);
		}

		auto& queue = *reinterpret_cast<UE::TArray<Notice>*>(a_messages + Game::kMessageQueue);
		for (std::int32_t i = 0; i < queue.Num(); ++i) {
			if (IsOurs(queue[i].seconds)) {
				Replace(queue[i].text, a_notice->text);
				queue[i].seconds = a_notice->seconds;
				if (i == 0) {
					a_messages[Game::kMessageTimeOver] = std::byte{ 1 };  // so the time can start again
					present(a_messages, &queue[0]);
				}
				return true;
			}
		}
		return false;
	}

	inline void Add(std::byte* a_messages, Notice* a_notice)
	{
		static REL::Relocation<void(void*, Notice*)> original{ Game::kAddMessage };
		bool                                         done = false;
		Game::Contain("a message about a quest", [&] { done = Handle(a_messages, a_notice); });
		if (!done) {
			original(a_messages, a_notice);
		}
	}

	// The game forgets the timer it starts here. Keep it, so that starting the time again stops
	// the one that's still running; the timer function does that by itself.
	inline void SetTimer(void* a_timers, std::uint64_t* a_timer, std::byte* a_callback, float a_seconds, bool a_loop, float a_first)
	{
		static REL::Relocation<void(void*, std::uint64_t*, std::byte*, float, bool, float)> original{ Game::kSetTimer };
		Game::Contain("a message's time", [&] {
			static std::unordered_map<const void*, std::uint64_t> timers;  // by view model
			a_timer = &timers[Game::ReadAt<const void*>(a_callback, Game::kTimerOwner)];
		});
		original(a_timers, a_timer, a_callback, a_seconds, a_loop, a_first);
	}
}

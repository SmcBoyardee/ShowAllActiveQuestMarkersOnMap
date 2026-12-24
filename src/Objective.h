#pragma once

// What to do next in each quest, for the labels: a short objective written for the newest journal
// entry or, for quests we don't know and in languages other than English, the end of the entry
// itself. The game side stores the entry, the interface side reads it.

#include "UE/F/FText.h"
#include "UE/U/UClass.h"
#include "UE/U/UFunction.h"
#include "UE/U/UObject.h"
#include "UE/U/UObjectGlobals.h"

#include "Settings.h"
#include "ShortObjectives.h"

namespace Objective
{
	constexpr REL::ID     kTranslate{ 308066 };  // std::string (key or text) -> FText, as every menu does it
	constexpr std::size_t kMaxLength = 140;
	constexpr std::size_t kLineLength = 64;  // nearly every objective fits on one line; both count Chinese and Japanese characters twice

	inline std::mutex                           lock;
	inline std::unordered_map<const void*, int> numbers;  // quest -> its number, for as long as the game runs
	inline std::vector<std::string>             entries;  // journal text by quest number
	inline std::vector<const void*>             quests;   // quest by its number

	inline std::atomic<int> tracked{ 0 };  // the active quest's number, or 0

	// Call with the lock held.
	inline int NumberLocked(const void* a_quest)
	{
		const auto number = numbers.try_emplace(a_quest, static_cast<int>(numbers.size()) + 1).first->second;
		const auto size = (std::max)(entries.size(), static_cast<std::size_t>(number) + 1);
		entries.resize(size);
		quests.resize(size);
		quests[number] = a_quest;
		return number;
	}

	inline int Number(const void* a_quest)
	{
		const std::scoped_lock guard{ lock };
		return a_quest ? NumberLocked(a_quest) : 0;
	}

	inline float Remember(const void* a_quest, std::string a_text)
	{
		const std::scoped_lock guard{ lock };
		const auto             number = NumberLocked(a_quest);
		entries[number] = std::move(a_text);
		return static_cast<float>(number);
	}

	inline const void* Quest(std::int32_t a_number)
	{
		const std::scoped_lock guard{ lock };
		return a_number > 0 && static_cast<std::size_t>(a_number) < quests.size() ? quests[a_number] : nullptr;
	}

	inline std::wstring Translate(const std::string& a_text)
	{
		static REL::Relocation<void*(UE::FText*, const std::string*)> translate{ kTranslate };

		UE::FText text;
		translate(&text, &a_text);
		const auto& string = text.ToString();
		const auto  data = UE::GetData(string);
		return data && UE::GetNum(string) > 1 ? std::wstring{ data } : std::wstring{};
	}

	// The short objectives are in English, so they're only for players who have the game in English.
	// Interface side only. If the engine can't say which language it is, take it for English.
	inline bool InEnglish()
	{
		struct
		{
			UE::FString language;
		} params;
		static_assert(sizeof(params) == 0x10);
		const auto library = UE::StaticFindObject(nullptr, nullptr, L"/Script/Engine.Default__KismetInternationalizationLibrary");
		const auto get = library ? library->GetClass()->FindFunctionByName(UE::FName{ "GetCurrentLanguage" }) : nullptr;
		if (get && get->parmsSize == sizeof(params)) {
			library->ProcessEvent(get, &params);
		}
		const auto         data = UE::GetData(params.language);
		const std::wstring language = data && UE::GetNum(params.language) > 1 ? data : L"";

		static std::optional<std::wstring> last;
		if (last != language) {
			last = language;
			REX::INFO("the game's language is {}", language.empty() ? "unknown" : Settings::Narrow(language));
		}
		return language.empty() || language.starts_with(L"en");
	}

	// Chinese and Japanese characters, which take the room of two others. Their texts have no spaces.
	inline bool IsWide(wchar_t a_char)
	{
		return (a_char >= 0x2E80 && a_char <= 0xA4CF) || (a_char >= 0xF900 && a_char <= 0xFAFF) || (a_char >= 0xFF01 && a_char <= 0xFF60);
	}

	inline std::size_t Width(std::wstring_view a_text)
	{
		return a_text.size() + static_cast<std::size_t>(std::ranges::count_if(a_text, IsWide));
	}

	// Journal entries tell what happened, then what to do: keep whole sentences from the end.
	inline std::wstring Shorten(const std::wstring& a_text)
	{
		std::wstring text;
		for (const auto c : a_text) {
			const bool space = c == L' ' || c == L'\n' || c == L'\r' || c == L'\t' || c == L'\xA0' || c == L'\x3000';
			if (!space) {
				text += c;
			} else if (!text.empty() && text.back() != L' ') {
				text += L' ';
			}
		}
		while (!text.empty() && text.back() == L' ') {
			text.pop_back();
		}

		std::size_t start = text.size();
		for (std::size_t width = 0; start > 0; --start) {
			width += IsWide(text[start - 1]) ? 2 : 1;
			if (width > kMaxLength) {
				break;
			}
		}
		if (start == 0) {
			return text;
		}
		constexpr std::wstring_view ends{ L".!?" };
		constexpr std::wstring_view wideEnds{ L"\x3002\xFF01\xFF1F" };
		for (auto i = start; i + 2 < text.size(); ++i) {
			if (ends.contains(text[i]) && text[i + 1] == L' ') {
				return text.substr(i + 2);
			}
			if (wideEnds.contains(text[i]) && IsWide(text[i + 1]) && !wideEnds.contains(text[i + 1]) && text[i + 1] != L'\x300D') {
				return text.substr(i + 1);
			}
		}
		const auto space = text.find(L' ', start);  // one very long sentence
		return L"\x2026" + text.substr(space == std::wstring::npos ? start : space + 1);
	}

	// Fill each line before starting the next. A line can end at a space or next to a wide character,
	// but not just before a mark that belongs to the character in front of it, or after an opening one.
	inline std::wstring Wrap(const std::wstring& a_text)
	{
		constexpr std::wstring_view closing{ L",.!?;:)\x2019\x201D\x2026\x3001\x3002\x300D\x300F\x3011\x30FC\xFF01\xFF09\xFF0C\xFF1A\xFF1B\xFF1F" };
		constexpr std::wstring_view opening{ L"(\x2018\x201C\x300C\x300E\x3010\xFF08" };

		std::wstring result;
		std::size_t  column = 0;
		for (std::size_t i = 0; i < a_text.size();) {
			const bool space = a_text[i] == L' ';
			if (space && ++i == a_text.size()) {
				break;
			}
			auto end = i;
			while (end < a_text.size() && a_text[end] != L' ') {
				++end;
				if (end < a_text.size() && (IsWide(a_text[end - 1]) || IsWide(a_text[end])) && !closing.contains(a_text[end]) && !opening.contains(a_text[end - 1])) {
					break;
				}
			}
			const auto piece = std::wstring_view{ a_text }.substr(i, end - i);
			const auto width = Width(piece);
			if (column && column + (space ? 1 : 0) + width > kLineLength) {
				result += L'\n';
				column = 0;
			} else if (column && space) {
				result += L' ';
				++column;
			}
			result += piece;
			column += width;
			i = end;
		}
		return result;
	}

	inline const Short* Find(std::string_view a_key)
	{
		static const auto table = [] {
			std::unordered_map<std::string_view, const Short*> result;
			for (const auto& item : kShort) {
				result.emplace(item.key, &item);
			}
			return result;
		}();
		const auto it = table.find(a_key);
		return it != table.end() ? it->second : nullptr;
	}

	inline const Short* FindByText(const std::wstring& a_text)
	{
		static const auto table = [] {
			std::unordered_map<std::uint64_t, const Short*> result;
			for (const auto& item : kShort) {
				if (item.textHash) {
					result.emplace(item.textHash, &item);
				}
			}
			return result;
		}();
		std::uint64_t hash = 0xcbf29ce484222325;
		for (const auto c : a_text) {
			if ((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) {
				hash = (hash ^ static_cast<std::uint64_t>(c)) * 0x100000001b3;
			}
		}
		const auto it = table.find(hash);
		return it != table.end() ? it->second : nullptr;
	}

	inline std::string_view Trim(std::string_view a_text)
	{
		constexpr std::string_view space{ " \t\r\n" };
		const auto                 first = a_text.find_first_not_of(space);
		return first == std::string_view::npos ? std::string_view{} : a_text.substr(first, a_text.find_last_not_of(space) - first + 1);
	}

	// The objective of the quest with this number, on one line; empty if there's nothing to show.
	inline std::wstring Text(float a_number)
	{
		std::string entry;
		{
			const std::scoped_lock guard{ lock };
			if (a_number >= 1.0f && a_number < static_cast<float>(entries.size())) {
				entry = entries[static_cast<std::size_t>(a_number)];
			}
		}
		if (entry.empty()) {
			return {};
		}

		// The first few entries go in the log, to show which way they were found.
		static std::set<std::string> logged;
		const auto                   log = [&](const char* a_how) {
			if (logged.size() < 20 && logged.insert(entry).second) {
				REX::INFO("journal entry {}: \"{}\"", a_how, entry.substr(0, 80));
			}
		};

		const bool   english = InEnglish();
		auto         known = english ? Find(Trim(entry)) : nullptr;
		std::wstring text;
		if (!english) {
			text = Translate(entry);
			log("shown in the game's language");
		} else if (!known) {
			text = Translate(entry);
			known = FindByText(text);
			log(known ? "found by its text" : "has no short objective");
		} else {
			log("found by its key");
		}
		if (known) {
			return std::wstring(known->objective.begin(), known->objective.end());
		}
		return text.starts_with(L"LOC_") || text.starts_with(L"[NL]") ? std::wstring{} : Shorten(text);
	}
}

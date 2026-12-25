#pragma once

// What to do next in each quest, for the labels: a short objective written for the newest journal
// entry or, for quests we don't know and in languages other than English, the end of the entry
// itself. The game side stores the entry, the interface side reads it.

#include "Engine.h"
#include "Settings.h"
#include "ShortObjectives.h"

namespace Objective
{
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

	inline int Remember(const void* a_quest, std::string a_text)
	{
		const std::scoped_lock guard{ lock };
		const auto             number = NumberLocked(a_quest);
		entries[number] = std::move(a_text);
		return number;
	}

	inline const void* Quest(std::int32_t a_number)
	{
		const std::scoped_lock guard{ lock };
		return a_number > 0 && static_cast<std::size_t>(a_number) < quests.size() ? quests[a_number] : nullptr;
	}

	inline std::wstring Translate(const std::string& a_text)
	{
		static REL::Relocation<void*(UE::FText*, const std::string*)> translate{ Game::kTranslate };

		UE::FText text;
		std::destroy_at(&text);
		translate(&text, &a_text);  // constructs it
		return Engine::ToString(text);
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
		const auto library = Engine::Object(L"/Script/Engine.Default__KismetInternationalizationLibrary");
		if (const auto get = Engine::Function(library, "GetCurrentLanguage", sizeof(params))) {
			library->ProcessEvent(get, &params);
		}
		const auto language = Engine::ToString(params.language);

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

	static_assert(std::ranges::adjacent_find(kShort, std::greater_equal{}, &Short::key) == std::end(kShort), "ShortObjectives.h has to stay in order, each key once");

	inline const Short* Find(std::string_view a_key)
	{
		const auto it = std::ranges::lower_bound(kShort, a_key, {}, &Short::key);
		return it != std::end(kShort) && it->key == a_key ? it : nullptr;
	}

	inline std::uint64_t Hash(std::wstring_view a_text)
	{
		std::uint64_t hash = 0xcbf29ce484222325;
		for (const auto c : a_text) {
			if ((c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) {
				hash = (hash ^ static_cast<std::uint64_t>(c)) * 0x100000001b3;
			}
		}
		return hash;
	}

	inline const Short* FindByText(std::wstring_view a_text)
	{
		const auto it = std::ranges::find(kShort, Hash(a_text), &Short::textHash);
		return it != std::end(kShort) ? it : nullptr;
	}

	// Whether a text has one of the words that nearly every English journal entry has, and that none
	// has in the game's other languages.
	inline bool LooksEnglish(std::wstring_view a_text)
	{
		constexpr std::wstring_view words[]{ L"the", L"that", L"this", L"with", L"from", L"should", L"must", L"they", L"would" };
		std::wstring                word;
		for (std::size_t i = 0; i <= a_text.size(); ++i) {
			const auto c = i < a_text.size() ? a_text[i] : L' ';
			if ((c >= L'a' && c <= L'z') || c >= 0x80) {
				word += c;
			} else if (c >= L'A' && c <= L'Z') {
				word += static_cast<wchar_t>(c - L'A' + L'a');
			} else {
				if (std::ranges::contains(words, word)) {
					return true;
				}
				word.clear();
			}
		}
		return false;
	}

	// A key the game has no text for
	inline bool IsMissing(std::wstring_view a_text)
	{
		return a_text.empty() || a_text.starts_with(L"LOC_") || a_text.starts_with(L"[NL]");
	}

	// Whether an entry still says what the objective was written for. With a fan translation it's in
	// another language, though the game takes that for English.
	inline bool IsStillFor(const Short& a_known, std::wstring_view a_text)
	{
		return IsMissing(a_text) || Hash(a_text) == a_known.textHash || LooksEnglish(a_text);
	}

	inline std::string_view Trim(std::string_view a_text)
	{
		constexpr std::string_view space{ " \t\r\n" };
		const auto                 first = a_text.find_first_not_of(space);
		return first == std::string_view::npos ? std::string_view{} : a_text.substr(first, a_text.find_last_not_of(space) - first + 1);
	}

	// The objective for a journal entry, on one line; empty if there's nothing to show. The entry is
	// its text, or the key of it.
	inline std::wstring TextFor(const std::string& a_entry)
	{
		if (a_entry.empty()) {
			return {};
		}

		const auto   text = Translate(a_entry);
		const Short* known = nullptr;
		const char*  how = "shown in the game's language";
		if (InEnglish()) {
			known = Find(Trim(a_entry));
			how = "found by its key";
			if (!known) {
				known = FindByText(text);
				how = known ? "found by its text" : "has no short objective";
			} else if (!IsStillFor(*known, text)) {
				known = nullptr;
				how = "isn't in English any more, so it's shown itself";
			}
		}
		// The first few entries go in the log, to show which way they were found.
		static std::set<std::string> logged;
		if (logged.size() < 20 && logged.insert(a_entry).second) {
			REX::INFO("journal entry {}: \"{}\"", how, a_entry.substr(0, 80));
		}
		if (known) {
			return std::wstring(known->objective.begin(), known->objective.end());
		}
		return IsMissing(text) ? std::wstring{} : Shorten(text);
	}

	// The objective of the quest with this number.
	inline std::wstring Text(int a_number)
	{
		std::string entry;
		{
			const std::scoped_lock guard{ lock };
			if (a_number > 0 && static_cast<std::size_t>(a_number) < entries.size()) {
				entry = entries[a_number];
			}
		}
		return TextFor(entry);
	}
}

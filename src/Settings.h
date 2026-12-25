#pragma once

// Settings, read once when the game starts from ShowAllActiveQuestMarkersOnMap.ini next to the
// plugin. The file is written with the defaults if it's missing. If it's from an older version,
// it's brought up to date: new settings are added, one that was replaced makes way for its
// replacement, and our own explanations are renewed. What the player wrote stays.

#include "REX/W32/KERNEL32.h"

extern "C" __declspec(dllimport) unsigned int __stdcall MapVirtualKeyW(unsigned int, unsigned int);
#pragma comment(lib, "user32.lib")

namespace Settings
{
	using Color = std::array<float, 4>;  // red, green, blue, opacity; linear, as the engine wants them

	inline bool worldMapQuests{ true };
	inline bool localMapQuests{ true };
	inline bool hoverLabels{ true };
	inline bool hoverObjectives{ true };
	inline int  objectiveSize{ 75 };
	inline bool outline{ true };
	inline Color outlineColor{ 1.0f, 0.62f, 0.12f, 1.0f };  // Gold
	inline int  trackedSize{ 100 };
	inline bool clickToTrack{ true };
	inline bool clickAgainToStop{ true };
	inline bool overlappingMarkers{ true };
	inline bool compassNames{ true };
	inline bool compassOtherNames{ true };  // or only the tracked quest's
	inline bool compassOtherQuests{ true };
	inline int  compassOtherOpacity{ 45 };
	constexpr int kNoLimit = (std::numeric_limits<int>::max)();
	inline int  compassOtherLimit{ kNoLimit };
	inline int  nextQuestKey{ 0xDD };      // ]
	inline int  previousQuestKey{ 0xDB };  // [
	inline int  objectiveKey{ 'O' };

	enum class Popup
	{
		kNone,
		kName,  // the quest's name
		kFull   // and its objective
	};
	inline Popup switchPopup{ Popup::kFull };     // on switching quests with a key
	inline Popup objectivePopup{ Popup::kFull };  // on a new objective

	inline constexpr std::string_view kDefaults =
		"; Show All Active Quest Markers on Map\r\n"
		"; 1 = on, 0 = off. Restart the game after changing anything here.\r\n"
		"; The mod starts with the recommended setup. To get it back, delete this file;\r\n"
		"; it's made again when the game starts.\r\n"
		"\r\n"
		"[Map]\r\n"
		"; Show markers for all your quests, not just the tracked one\r\n"
		"AllQuestsOnWorldMap=1\r\n"
		"AllQuestsOnLocalMap=1\r\n"
		"; Show the quest's name when you point at its marker\r\n"
		"HoverLabels=1\r\n"
		"; Also show its objective there\r\n"
		"HoverObjectives=1\r\n"
		"; Size of the text under the name in that label, in percent of the name's, from 50 to 125\r\n"
		"ObjectiveTextSize=75\r\n"
		"; Color of the outline on the tracked quest's marker: Gold, Yellow, Orange, Red, Pink, Purple,\r\n"
		"; Blue, Cyan, Green, Black, or a web color such as FF8800. None keeps the white one that every\r\n"
		"; marker has. If gold is hard to tell from that, try Cyan or Pink.\r\n"
		"OutlineColor=Gold\r\n"
		"; Size of the tracked quest's marker in percent, from 50 to 200. 100 is the game's own size.\r\n"
		"; If you want it to stand out more, try 115 (a little bigger) or 135 (much bigger).\r\n"
		"TrackedMarkerSize=100\r\n"
		"; Click a quest marker to track that quest\r\n"
		"ClickToTrack=1\r\n"
		"; Click the tracked quest's marker again to stop tracking it. Where markers overlap, that's\r\n"
		"; after you've been through them all.\r\n"
		"ClickAgainToStop=1\r\n"
		"; Where markers overlap, list those quests in the label and let each click move to the next one\r\n"
		"OverlappingMarkers=1\r\n"
		"\r\n"
		"[Compass]\r\n"
		"; Show quest names next to the distance: All, Tracked (only the tracked quest's) or None\r\n"
		"QuestNames=All\r\n"
		"; Also show your other quests, as faint markers\r\n"
		"OtherQuests=1\r\n"
		"; How visible those are, from 10 to 100\r\n"
		"OtherQuestsOpacity=45\r\n"
		"; How many of those to show, the nearest first: a number, or All\r\n"
		"OtherQuestsLimit=All\r\n"
		"\r\n"
		"[Keys]\r\n"
		"; Keys to switch the tracked quest while playing: a letter, a digit, F1 to F24, one of\r\n"
		"; [ ] ; ' , . / \\ - =  or Home, End, PageUp, PageDown, Insert, Delete, Up, Down, Left, Right,\r\n"
		"; Num0 to Num9 (with Num Lock on), Mouse3 (pressing the wheel), Mouse4 or Mouse5. None for no key.\r\n"
		"; Punctuation goes by its place on a US keyboard: [ and ] are the two keys right of P. Avoid \\\r\n"
		"; on a UK keyboard: that's the # key there, which can also open the game's console.\r\n"
		"NextQuest=]\r\n"
		"PreviousQuest=[\r\n"
		"; Key to show the tracked quest's name and objective again: one of those above, or None\r\n"
		"ObjectiveKey=O\r\n"
		"\r\n"
		"[Popups]\r\n"
		"; What appears on the screen when you switch quests with NextQuest or PreviousQuest:\r\n"
		"; Full (the quest's name and objective), Name (only its name) or None (nothing)\r\n"
		"QuestSwitchPopup=Full\r\n"
		"; What appears when the tracked quest gets a new objective: Full, Name or None, as above.\r\n"
		"; It comes after the game's own window or message about the quest, which always stays.\r\n"
		"NewObjectivePopup=Full\r\n";

	inline std::wstring Upper(std::wstring_view a_text)
	{
		std::wstring result{ a_text };
		for (auto& c : result) {
			c = c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
		}
		return result;
	}

	// A setting's first word, in capitals. What follows it (a percent sign, a comment) doesn't matter.
	inline std::wstring FirstWord(std::wstring_view a_text)
	{
		return Upper(a_text.substr(0, a_text.find_first_of(L" \t")));
	}

	// The Windows key code for a key's name; 0 for none.
	inline int KeyCode(std::wstring_view a_name)
	{
		const auto name = FirstWord(a_name);
		if (name.size() == 1) {
			const auto c = name[0];
			if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) {
				return c;
			}
			// Which code a punctuation key has, and whether there is one for a character, depends on
			// the keyboard layout, so go by where they are on a US keyboard.
			struct Placed
			{
				wchar_t      key;
				unsigned int place;  // scan code
				int          code;   // US
			};
			constexpr Placed placed[]{ { L'[', 0x1A, 0xDB }, { L']', 0x1B, 0xDD }, { L';', 0x27, 0xBA }, { L'\'', 0x28, 0xDE }, { L'\\', 0x2B, 0xDC }, { L',', 0x33, 0xBC }, { L'.', 0x34, 0xBE }, { L'/', 0x35, 0xBF }, { L'-', 0x0C, 0xBD }, { L'=', 0x0D, 0xBB } };
			for (const auto& [key, place, code] : placed) {
				if (c == key) {
					constexpr unsigned int kPlaceToCode = 1;  // MAPVK_VSC_TO_VK
					const auto             here = static_cast<int>(MapVirtualKeyW(place, kPlaceToCode));
					return here ? here : code;
				}
			}
			return 0;
		}
		constexpr std::pair<std::wstring_view, int> named[]{
			{ L"HOME", 0x24 }, { L"END", 0x23 }, { L"PAGEUP", 0x21 }, { L"PAGEDOWN", 0x22 }, { L"INSERT", 0x2D }, { L"DELETE", 0x2E },
			{ L"LEFT", 0x25 }, { L"UP", 0x26 }, { L"RIGHT", 0x27 }, { L"DOWN", 0x28 }, { L"MOUSE3", 0x04 }, { L"MOUSE4", 0x05 }, { L"MOUSE5", 0x06 }
		};
		for (const auto& [key, code] : named) {
			if (name == key) {
				return code;
			}
		}
		if (name.size() == 4 && name.starts_with(L"NUM") && name[3] >= L'0' && name[3] <= L'9') {
			return 0x60 + (name[3] - L'0');
		}
		if ((name.size() == 2 || name.size() == 3) && name[0] == L'F') {
			int number = 0;
			for (const auto c : name.substr(1)) {
				if (c < L'0' || c > L'9') {
					return 0;
				}
				number = number * 10 + (c - L'0');
			}
			return number >= 1 && number <= 24 ? 0x6F + number : 0;
		}
		return 0;
	}

	// A color's name, or a web color: six hexadecimal digits, or three for short, with or without
	// a # in front.
	inline std::optional<Color> ParseColor(std::wstring_view a_text)
	{
		if (a_text.starts_with(L'#')) {
			a_text.remove_prefix(1);
		}
		const auto word = Upper(a_text.substr(0, a_text.find_first_of(L" \t;")));
		constexpr std::pair<std::wstring_view, std::uint32_t> names[]{
			{ L"YELLOW", 0xFFF000 }, { L"ORANGE", 0xFF8800 }, { L"RED", 0xFF2020 }, { L"PINK", 0xFF4FC8 }, { L"PURPLE", 0xA040FF },
			{ L"BLUE", 0x2878FF }, { L"CYAN", 0x00E5FF }, { L"GREEN", 0x30E040 }, { L"WHITE", 0xFFFFFF }, { L"BLACK", 0x000000 }
		};
		if (word == L"GOLD") {
			return Color{ 1.0f, 0.62f, 0.12f, 1.0f };
		}
		std::optional<std::uint32_t> web;
		for (const auto& [name, value] : names) {
			if (word == name) {
				web = value;
			}
		}
		if (!web) {
			if (word.size() != 6 && word.size() != 3) {
				return std::nullopt;
			}
			std::uint32_t value = 0;
			for (const auto c : word) {
				const auto digit = c >= L'0' && c <= L'9' ? c - L'0' : c >= L'A' && c <= L'F' ? c - L'A' + 10 : -1;
				if (digit < 0) {
					return std::nullopt;
				}
				const auto bits = static_cast<std::uint32_t>(digit);
				value = word.size() == 6 ? value * 16 + bits : value * 256 + bits * 17;  // F80 is short for FF8800
			}
			web = value;
		}
		const auto linear = [&](int a_shift) {
			const auto value = static_cast<float>((*web >> a_shift) & 0xFF) / 255.0f;
			return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
		};
		return Color{ linear(16), linear(8), linear(0), 1.0f };
	}

	// The number a setting starts with, if it does. What follows it (a percent sign, a comment) doesn't matter.
	inline std::optional<int> ParseNumber(std::wstring_view a_text)
	{
		const bool  negative = a_text.starts_with(L'-');
		std::size_t at = negative ? 1 : 0;
		const auto  first = at;
		int         number = 0;
		for (; at < a_text.size() && a_text[at] >= L'0' && a_text[at] <= L'9'; ++at) {
			number = (std::min)(number * 10 + (a_text[at] - L'0'), 1'000'000);
		}
		if (at == first) {
			return std::nullopt;
		}
		return negative ? -number : number;
	}

	// 1 or 0, on or off, true or false, yes or no.
	inline std::optional<bool> ParseToggle(std::wstring_view a_text)
	{
		if (const auto number = ParseNumber(a_text)) {
			return *number != 0;
		}
		std::wstring word;
		for (const auto c : a_text) {
			const auto lower = c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c;
			if (lower < L'a' || lower > L'z') {
				break;
			}
			word += lower;
		}
		if (word == L"on" || word == L"true" || word == L"yes") {
			return true;
		}
		if (word == L"off" || word == L"false" || word == L"no") {
			return false;
		}
		return std::nullopt;
	}

	// Full, Name or None. On and off work too.
	inline std::optional<Popup> ParsePopup(std::wstring_view a_text)
	{
		const auto word = Upper(a_text.substr(0, a_text.find_first_of(L" \t;")));
		if (word == L"FULL") {
			return Popup::kFull;
		}
		if (word == L"NAME") {
			return Popup::kName;
		}
		if (word == L"NONE") {
			return Popup::kNone;
		}
		const auto on = ParseToggle(a_text);
		return on ? std::optional{ *on ? Popup::kFull : Popup::kNone } : std::nullopt;
	}

	inline std::string_view NameOf(Popup a_popup)
	{
		return a_popup == Popup::kFull ? "Full" : a_popup == Popup::kName ? "Name" : "None";
	}

	// Until 0.9.5 there were two settings for the pop-up on switching: whether there is one, and
	// whether it has the objective.
	inline Popup FromOldPopup(std::optional<bool> a_message, std::optional<bool> a_objective)
	{
		return !a_message.value_or(true) ? Popup::kNone : a_objective.value_or(true) ? Popup::kFull : Popup::kName;
	}

	// A setting's name for the log; they're all plain letters.
	inline std::string Narrow(std::wstring_view a_text)
	{
		std::string result;
		for (const auto c : a_text) {
			result += static_cast<char>(c);
		}
		return result;
	}

	inline std::string_view TrimLine(std::string_view a_line)
	{
		const auto first = a_line.find_first_not_of(" \t\r\n");
		return first == std::string_view::npos ? std::string_view{} : a_line.substr(first, a_line.find_last_not_of(" \t\r\n") - first + 1);
	}

	// A settings file taken apart: each setting, and the comment lines right above it.
	struct Entry
	{
		std::string section;  // in capitals, like the key: Windows doesn't tell them apart
		std::string key;
		std::string comment;
		std::string line;
		std::size_t end;  // where the line after it starts
	};

	struct Parsed
	{
		std::vector<Entry>                 entries;
		std::map<std::string, std::size_t> sections;        // where the line after the heading starts
		std::size_t                        headerEnd{ 0 };  // where the comment lines at the top end
	};

	inline Parsed Parse(std::string_view a_text)
	{
		const auto capitals = [](std::string_view a_word) {
			std::string result{ a_word };
			for (auto& c : result) {
				c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
			}
			return result;
		};
		Parsed      parsed;
		std::string section;
		std::string comment;
		for (std::size_t at = 0; at < a_text.size();) {
			const auto newline = a_text.find('\n', at);
			const auto end = newline == std::string_view::npos ? a_text.size() : newline + 1;
			const auto whole = a_text.substr(at, end - at);
			const auto line = TrimLine(whole);
			at = end;
			if (line.starts_with(';')) {
				comment += whole;
				parsed.headerEnd = comment.size() == end ? end : parsed.headerEnd;
				continue;
			}
			if (line.starts_with('[')) {
				section = capitals(TrimLine(line.substr(1, line.find(']') - 1)));
				parsed.sections.try_emplace(section, end);
			} else if (const auto equals = line.find('='); equals != std::string_view::npos) {
				parsed.entries.push_back({ section, capitals(TrimLine(line.substr(0, equals))), comment, std::string{ whole }, end });
			}
			comment.clear();
		}
		return parsed;
	}

	// What the file said in 0.9.4 and 0.9.5, where that has changed since
	inline constexpr std::string_view kOldHeader =
		"; Show All Active Quest Markers On Map\n"
		"; 1 = on, 0 = off. Restart the game after changing anything here.\n"
		"; The values below are the recommended setup. To get them back, delete this file;\n"
		"; it's made again when the game starts.\n";

	struct Old
	{
		std::string_view section, key, newKey, comment;
		std::string_view on, off;  // words to use for 1 and 0, if it isn't a matter of on and off any more
	};
	inline constexpr Old kOld[]{
		{ "MAP", "GOLDOUTLINE", "OUTLINECOLOR", "; Give the tracked quest's marker a gold outline\n", "Gold", "None" },
		{ "MAP", "CLICKAGAINTOSTOP", "CLICKAGAINTOSTOP", "; Click the tracked quest's marker again to stop tracking it\n" },
		{ "MAP", "OVERLAPPINGMARKERS", "OVERLAPPINGMARKERS", "; Where markers overlap, list every quest there and let each click move to the next one\n" },
		{ "COMPASS", "QUESTNAMES", "QUESTNAMES", "; Show the quest's name next to the distance\n", "All", "None" },
		{ "KEYS", "NEXTQUEST", "NEXTQUEST", "; Switch the tracked quest while playing. Use a letter, a digit, F1 to F24,\n; or one of [ ] ; ' , . / \\ - =   Leave empty for no key.\n" },
		{ "KEYS", "NEXTQUEST", "NEXTQUEST", "; Keys to switch the tracked quest while playing: a letter, a digit, F1 to F24, one of\n; [ ] ; ' , . / \\ - =  or Home, End, PageUp, PageDown, Insert, Delete, Up, Down, Left, Right,\n; Num0 to Num9 (with Num Lock on), Mouse3 (pressing the wheel), Mouse4 or Mouse5. None for no key.\n; Punctuation goes by its place on a US keyboard: [ and ] are the two keys right of P.\n" }
	};

	inline std::string WithoutReturns(std::string_view a_text)
	{
		std::string result{ a_text };
		std::erase(result, '\r');
		return result;
	}

	inline const Entry* Find(const Parsed& a_parsed, std::string_view a_section, std::string_view a_key)
	{
		const auto it = std::ranges::find_if(a_parsed.entries, [&](const Entry& a_entry) { return a_entry.section == a_section && a_entry.key == a_key; });
		return it != a_parsed.entries.end() ? &*it : nullptr;
	}

	// Renew our own explanations and what goes with them; an explanation that the player changed
	// stays, and so does a setting we only explain better now. Gives whether anything changed.
	inline bool RenewOld(std::string& a_text)
	{
		const auto before = a_text;
		const auto defaults = Parse(kDefaults);

		const auto headerEnd = Parse(a_text).headerEnd;
		if (WithoutReturns(std::string_view{ a_text }.substr(0, headerEnd)) == kOldHeader) {
			a_text.replace(0, headerEnd, kDefaults.substr(0, defaults.headerEnd));
		}
		for (const auto& old : kOld) {
			const auto  now = Parse(a_text);
			const auto  entry = Find(now, old.section, old.key);
			const auto  fresh = Find(defaults, old.section, old.newKey);
			const bool  replaced = old.key != old.newKey;
			const bool  ours = entry && WithoutReturns(entry->comment) == old.comment;
			std::string with;
			if (!entry || (!ours && !replaced)) {
				continue;
			}
			if (!replaced || !Find(now, old.section, old.newKey)) {
				auto line = replaced ? fresh->line : entry->line;
				if (!old.on.empty()) {
					const auto value = TrimLine(std::string_view{ entry->line }.substr(entry->line.find('=') + 1));
					if (const auto on = ParseToggle(std::wstring(value.begin(), value.end()))) {
						const auto note = value.find(';');
						line = fresh->line.substr(0, fresh->line.find('=') + 1) + std::string{ *on ? old.on : old.off } +
						       (note == std::string_view::npos ? "" : " " + std::string{ value.substr(note) }) + "\r\n";
					}
				}
				with = fresh->comment + line;
			}
			auto start = entry->end - entry->line.size();
			if (ours) {
				start -= entry->comment.size();
			}
			a_text.replace(start, entry->end - start, with);
		}
		return a_text != before;
	}

	// Take out the two old settings for the pop-up on switching. Gives what to set the new one to,
	// with the player's note if there was one; nothing if they aren't there.
	inline std::optional<std::string> TakeOldPopup(std::string& a_text)
	{
		constexpr std::pair<std::string_view, std::string_view> old[]{
			{ "SHOWMESSAGE", "; Show the quest's name on the screen when you switch\n" },
			{ "MESSAGEOBJECTIVE", "; Also show its objective there\n" }
		};
		std::optional<bool> values[2];
		std::string         note;
		bool                found = false;
		for (std::size_t i = 0; i < 2; ++i) {
			const auto now = Parse(a_text);
			const auto entry = Find(now, "KEYS", old[i].first);
			if (!entry) {
				continue;
			}
			found = true;
			const auto value = TrimLine(std::string_view{ entry->line }.substr(entry->line.find('=') + 1));
			values[i] = ParseToggle(std::wstring(value.begin(), value.end()));
			if (const auto at = value.find(';'); at != std::string_view::npos) {
				note += " " + std::string{ value.substr(at) };
			}
			const auto size = entry->line.size() + (WithoutReturns(entry->comment) == old[i].second ? entry->comment.size() : 0);
			a_text.erase(entry->end - size, size);
		}
		return found ? std::optional{ std::string{ NameOf(FromOldPopup(values[0], values[1])) } + note } : std::nullopt;
	}

	// The same file with the settings it lacks, each after the one it follows in the defaults.
	// Also says what changed.
	inline std::pair<std::string, std::string> AddMissing(std::string a_text)
	{
		if (!a_text.empty() && !a_text.ends_with('\n')) {
			a_text += "\r\n";
		}
		const bool  replaced = Find(Parse(a_text), "MAP", "GOLDOUTLINE");
		std::string changes = RenewOld(a_text) ? (replaced ? "OutlineColor replaces GoldOutline" : "explanations renewed") : "";
		const auto  oldPopup = TakeOldPopup(a_text);
		if (oldPopup) {
			changes += (changes.empty() ? "" : ", ") + std::string{ "QuestSwitchPopup replaces ShowMessage and MessageObjective" };
		}
		std::string previous;  // the default just before, if it's in the same section
		std::string section;
		for (auto& entry : Parse(kDefaults).entries) {
			const bool fromOld = oldPopup && entry.key == "QUESTSWITCHPOPUP";
			if (fromOld) {
				entry.line = entry.line.substr(0, entry.line.find('=') + 1) + *oldPopup + "\r\n";
			}
			if (entry.section != section) {
				section = entry.section;
				previous.clear();
			}
			const auto now = Parse(a_text);
			if (!Find(now, entry.section, entry.key)) {
				const auto after = Find(now, entry.section, previous);
				const auto heading = now.sections.find(entry.section);
				if (after) {
					a_text.insert(after->end, entry.comment + entry.line);
				} else if (heading != now.sections.end()) {
					a_text.insert(heading->second, entry.comment + entry.line);
				} else {
					const auto name = std::string{ entry.section[0] } + [&] {
						std::string rest = entry.section.substr(1);
						for (auto& c : rest) {
							c = static_cast<char>(c - 'A' + 'a');
						}
						return rest;
					}();
					a_text += (a_text.empty() ? "[" : "\r\n[") + name + "]\r\n" + entry.comment + entry.line;
				}
				if (!fromOld) {
					changes += (changes.empty() ? "" : ", ") + std::string{ TrimLine(std::string_view{ entry.line }.substr(0, entry.line.find('='))) } + " is new";
				}
			}
			previous = entry.key;
		}
		return { std::move(a_text), std::move(changes) };
	}

	inline void Update(const std::filesystem::path& a_path)
	{
		std::string text;
		{
			std::ifstream file{ a_path, std::ios::binary };
			if (!file) {
				return;
			}
			text.assign(std::istreambuf_iterator<char>{ file }, {});
		}
		constexpr std::size_t kTooBig = 64 * 1024;
		if (text.size() > kTooBig || text.find('\0') != std::string::npos) {
			return;  // not a file we know how to add to; two bytes per letter, for example
		}
		const auto [updated, changes] = AddMissing(text);
		if (changes.empty()) {
			return;
		}
		std::ofstream file{ a_path, std::ios::binary };
		file << updated;
		file.close();
		REX::INFO("settings file {}: {}", file ? "updated" : "is from an older version and couldn't be updated", changes);
	}

	inline void Load()
	{
		wchar_t    exe[1024]{};
		const auto length = REX::W32::GetModuleFileNameW(nullptr, exe, 1024);
		if (length == 0 || length >= 1024) {
			REX::ERROR("can't find the settings file's folder; using the defaults");
			return;
		}
		const auto      path = std::filesystem::path{ exe }.parent_path() / L"obse" / L"plugins" / L"ShowAllActiveQuestMarkersOnMap.ini";
		std::error_code error;
		if (!std::filesystem::exists(path, error) && !error) {
			std::ofstream file{ path, std::ios::binary };
			file << kDefaults;
			file.close();
			REX::INFO("settings file {}", file ? "created" : "couldn't be created; using the defaults");
		} else {
			Update(path);
		}

		// Read them as text: Windows' own function for numbers takes any word for 0.
		const auto read = [&](const wchar_t* a_section, const wchar_t* a_key) -> std::optional<std::wstring> {
			constexpr const wchar_t* missing = L"(missing)";
			wchar_t                  text[64]{};
			REX::W32::GetPrivateProfileStringW(a_section, a_key, missing, text, 64, path.c_str());
			return std::wstring_view{ text } == missing ? std::nullopt : std::optional<std::wstring>{ text };
		};
		const auto number = [&](const wchar_t* a_section, const wchar_t* a_key, int& a_value, int a_min, int a_max) {
			const auto text = read(a_section, a_key);
			const auto value = text ? ParseNumber(*text) : a_value;
			if (!value) {
				REX::ERROR("settings: {} should be a number from {} to {}; using the default, {}", Narrow(a_key), a_min, a_max, a_value);
				return;
			}
			a_value = std::clamp(*value, a_min, a_max);
		};
		const auto toggle = [&](const wchar_t* a_section, const wchar_t* a_key, bool& a_value) {
			const auto text = read(a_section, a_key);
			const auto value = text ? ParseToggle(*text) : a_value;
			if (!value) {
				REX::ERROR("settings: {} should be 1 (on) or 0 (off); using the default, {:d}", Narrow(a_key), a_value);
				return;
			}
			a_value = *value;
		};
		const auto popup = [&](const wchar_t* a_key, Popup& a_value) {
			const auto text = read(L"Popups", a_key);
			const auto value = text ? ParsePopup(*text) : a_value;
			if (!value) {
				REX::ERROR("settings: {} should be Full, Name or None; using the default, {}", Narrow(a_key), NameOf(a_value));
				return;
			}
			a_value = *value;
		};
		const auto key = [&](const wchar_t* a_key, const wchar_t* a_default) {
			const auto text = read(L"Keys", a_key).value_or(a_default);
			const auto code = KeyCode(text);
			if (!text.empty() && !code && FirstWord(text) != L"NONE") {
				REX::ERROR("settings: {} isn't set to a key this mod knows, so it has no key", Narrow(a_key));
			}
			return code;
		};
		toggle(L"Map", L"AllQuestsOnWorldMap", worldMapQuests);
		toggle(L"Map", L"AllQuestsOnLocalMap", localMapQuests);
		toggle(L"Map", L"HoverLabels", hoverLabels);
		toggle(L"Map", L"HoverObjectives", hoverObjectives);
		number(L"Map", L"ObjectiveTextSize", objectiveSize, 50, 125);
		if (const auto text = read(L"Map", L"OutlineColor")) {
			if (const auto color = ParseColor(*text)) {
				outlineColor = *color;
			} else if (FirstWord(*text) == L"NONE") {
				outline = false;
			} else if (const auto on = ParseToggle(*text)) {
				outline = *on;
			} else {
				REX::ERROR("settings: OutlineColor should be a color's name, a web color such as FF8800, or None; using the default, Gold");
			}
		} else {
			toggle(L"Map", L"GoldOutline", outline);  // a file that couldn't be updated
		}
		number(L"Map", L"TrackedMarkerSize", trackedSize, 50, 200);
		toggle(L"Map", L"ClickToTrack", clickToTrack);
		toggle(L"Map", L"ClickAgainToStop", clickAgainToStop);
		toggle(L"Map", L"OverlappingMarkers", overlappingMarkers);
		if (const auto text = read(L"Compass", L"QuestNames"); text && FirstWord(*text) != L"ALL") {
			if (FirstWord(*text) == L"TRACKED") {
				compassOtherNames = false;
			} else if (const auto on = FirstWord(*text) == L"NONE" ? false : ParseToggle(*text)) {
				compassNames = *on;
			} else {
				REX::ERROR("settings: QuestNames should be All, Tracked or None; using the default, All");
			}
		}
		toggle(L"Compass", L"OtherQuests", compassOtherQuests);
		number(L"Compass", L"OtherQuestsOpacity", compassOtherOpacity, 10, 100);
		if (const auto text = read(L"Compass", L"OtherQuestsLimit"); text && FirstWord(*text) != L"ALL") {
			if (const auto limit = FirstWord(*text) == L"NONE" ? 0 : ParseNumber(*text)) {
				compassOtherLimit = std::clamp(*limit, 0, kNoLimit);
			} else {
				REX::ERROR("settings: OtherQuestsLimit should be a number or All; using the default, All");
			}
		}
		nextQuestKey = key(L"NextQuest", L"]");
		previousQuestKey = key(L"PreviousQuest", L"[");
		if (nextQuestKey && nextQuestKey == previousQuestKey) {
			REX::ERROR("settings: NextQuest and PreviousQuest are the same key, so it only switches to the next quest");
		}
		objectiveKey = key(L"ObjectiveKey", L"O");
		if (objectiveKey && (objectiveKey == nextQuestKey || objectiveKey == previousQuestKey)) {
			REX::INFO("settings: ObjectiveKey is also a key to switch quests, so it only does that");  // no error: it may be new to this file
			objectiveKey = 0;
		}
		if (!read(L"Popups", L"QuestSwitchPopup")) {  // a file that couldn't be updated
			const auto old = [&](const wchar_t* a_key) { return ParseToggle(read(L"Keys", a_key).value_or(L"")); };
			switchPopup = FromOldPopup(old(L"ShowMessage"), old(L"MessageObjective"));
		}
		popup(L"QuestSwitchPopup", switchPopup);
		popup(L"NewObjectivePopup", objectivePopup);

		REX::INFO("settings: all quests on world map {:d}, local map {:d}; labels {:d}, objectives {:d} at {}%; outline {:d} ({:.2f} {:.2f} {:.2f}), size {}%; click {:d}, stop {:d}, overlapping {:d}",
			worldMapQuests, localMapQuests, hoverLabels, hoverObjectives, objectiveSize, outline, outlineColor[0], outlineColor[1], outlineColor[2], trackedSize, clickToTrack, clickAgainToStop, overlappingMarkers);
		REX::INFO("settings: compass names {}, others {:d} at {}%, limit {}; keys {:X} {:X}, objective key {:X}; pop-up on switching {}, on a new objective {}",
			!compassNames ? "none" : compassOtherNames ? "all" : "tracked", compassOtherQuests, compassOtherOpacity, compassOtherLimit < kNoLimit ? std::to_string(compassOtherLimit) : "all", nextQuestKey, previousQuestKey, objectiveKey, NameOf(switchPopup), NameOf(objectivePopup));
	}
}

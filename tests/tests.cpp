// Checks the parts of the mod that work without the game: its settings file, the short objectives,
// how long texts are shortened and broken into lines, and where clicks on overlapping markers lead.
// Run it with "xmake test".

#include "Hover.h"
#include "Message.h"

#include <print>

namespace
{
	int checks = 0;
	int wrong = 0;

	void Check(bool a_right, std::string_view a_what)
	{
		++checks;
		if (!a_right) {
			++wrong;
			std::println("WRONG: {}", a_what);
		}
	}

	std::string Ascii(std::wstring_view a_text)
	{
		return Settings::Narrow(a_text);
	}

	// ---- the settings file

	// What 0.9.4 wrote the first time it ran
	constexpr std::string_view kFrom094 =
		"; Show All Active Quest Markers On Map\r\n"
		"; 1 = on, 0 = off. Restart the game after changing anything here.\r\n"
		"; The values below are the recommended setup. To get them back, delete this file;\r\n"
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
		"; Give the tracked quest's marker a gold outline\r\n"
		"GoldOutline=1\r\n"
		"; Size of the tracked quest's marker in percent, from 50 to 200. 100 is the game's own size.\r\n"
		"; If you want it to stand out more, try 115 (a little bigger) or 135 (much bigger).\r\n"
		"TrackedMarkerSize=100\r\n"
		"; Click a quest marker to track that quest\r\n"
		"ClickToTrack=1\r\n"
		"; Click the tracked quest's marker again to stop tracking it\r\n"
		"ClickAgainToStop=1\r\n"
		"; Where markers overlap, list every quest there and let each click move to the next one\r\n"
		"OverlappingMarkers=1\r\n"
		"\r\n"
		"[Compass]\r\n"
		"; Show the quest's name next to the distance\r\n"
		"QuestNames=1\r\n"
		"; Also show your other quests, as faint markers\r\n"
		"OtherQuests=1\r\n"
		"; How visible those are, from 10 to 100\r\n"
		"OtherQuestsOpacity=45\r\n"
		"\r\n"
		"[Keys]\r\n"
		"; Switch the tracked quest while playing. Use a letter, a digit, F1 to F24,\r\n"
		"; or one of [ ] ; ' , . / \\ - =   Leave empty for no key.\r\n"
		"NextQuest=]\r\n"
		"PreviousQuest=[\r\n"
		"; Show the quest's name on the screen when you switch\r\n"
		"ShowMessage=1\r\n"
		"; Also show its objective there\r\n"
		"MessageObjective=1\r\n";

	std::string With(std::string a_text, std::string_view a_old, std::string_view a_new)
	{
		const auto at = a_text.find(a_old);
		Check(at != std::string::npos, std::format("the test's own text has {}", a_old));
		return at == std::string::npos ? a_text : a_text.replace(at, a_old.size(), a_new);
	}

	std::string Updated(std::string_view a_text)
	{
		return Settings::AddMissing(std::string{ a_text }).first;
	}

	void SettingsFile()
	{
		const std::string fresh{ Settings::kDefaults };
		Check(Settings::AddMissing(fresh).second.empty(), "a new settings file needs no update");
		Check(Updated("") == Updated(Updated("")) && Settings::Parse(Updated("")).entries.size() == Settings::Parse(fresh).entries.size(), "an empty file gets every setting");
		Check(Updated(kFrom094) == fresh, "an unchanged file from 0.9.4 becomes the same as a new one");

		// Choices, notes and settings of the player's own stay, however old the file is.
		auto changed = With(std::string{ kFrom094 }, "GoldOutline=1", "GoldOutline=0 ; too bright");
		changed = With(changed, "QuestNames=1", "QuestNames=off");
		changed = With(changed, "NextQuest=]", "NextQuest=N");
		changed = With(changed, "; Click a quest marker to track that quest", "; my own words");
		changed = With(changed, "[Compass]", "Mine=5\r\n\r\n[Compass]");
		const auto now = Updated(changed);
		for (const auto line : { "OutlineColor=None ; too bright\r\n", "QuestNames=None\r\n", "NextQuest=N\r\n", "; my own words\r\nClickToTrack=1\r\n", "Mine=5\r\n", "OtherQuestsLimit=All\r\n" }) {
			Check(now.contains(line), std::format("after an update there's still, or now, a line {}", Settings::TrimLine(line)));
		}
		Check(!now.contains("GoldOutline"), "GoldOutline makes way for OutlineColor");
		Check(Updated(now) == now, "updating twice changes nothing more");

		// The two old settings for the pop-up on switching become one.
		struct
		{
			std::string_view message, objective, now;
		} constexpr popups[]{ { "1", "1", "Full" }, { "1", "0", "Name" }, { "0", "1", "None" }, { "0", "0", "None" }, { "off", "yes", "None" }, { "on ; mine", "no", "Name ; mine" }, { "what", "", "Full" } };
		for (const auto& [message, objective, popup] : popups) {
			auto old = With(std::string{ kFrom094 }, "ShowMessage=1", std::format("ShowMessage={}", message));
			old = With(old, "MessageObjective=1", std::format("MessageObjective={}", objective));
			Check(Updated(old) == With(fresh, "QuestSwitchPopup=Full", std::format("QuestSwitchPopup={}", popup)), std::format("ShowMessage={} and MessageObjective={} become QuestSwitchPopup={}", message, objective, popup));
		}
		Check(Updated(With(std::string{ kFrom094 }, "; Show the quest's name on the screen when you switch\r\nShowMessage=1\r\n", "")) == fresh, "one of them is enough");
		Check(Updated(With(fresh, "PreviousQuest=[\r\n", "PreviousQuest=[\r\nShowMessage=0\r\n")) == fresh, "if the new setting is there, the old ones don't matter");
		Check(Updated(With(std::string{ kFrom094 }, "; Show the quest's name on the screen when you switch", "; my own words")).contains("; my own words\r\n"), "a note above an old setting stays");

		// Losing any one line is repaired, and nothing else is touched.
		for (const auto& entry : Settings::Parse(fresh).entries) {
			const auto repaired = Settings::Parse(Updated(With(fresh, entry.line, "")));
			Check(Settings::Find(repaired, entry.section, entry.key) && repaired.entries.size() == Settings::Parse(fresh).entries.size(), std::format("{} comes back", entry.key));
		}
	}

	// The defaults in the file and the ones in the code have to be the same.
	void Defaults()
	{
		using namespace Settings;
		const auto all = [] {
			return std::tuple{ std::tuple{ worldMapQuests, localMapQuests, hoverLabels, hoverObjectives, objectiveSize, outline, outlineColor, trackedSize, clickToTrack, clickAgainToStop, overlappingMarkers },
				std::tuple{ compassNames, compassOtherNames, compassOtherQuests, compassOtherOpacity, compassOtherLimit, switchPopup, objectivePopup } };
		};
		wchar_t exe[1024]{};
		REX::W32::GetModuleFileNameW(nullptr, exe, 1024);
		const auto folder = std::filesystem::path{ exe }.parent_path() / L"obse" / L"plugins";
		const auto file = folder / L"ShowAllActiveQuestMarkersOnMap.ini";
		std::filesystem::create_directories(folder);
		std::filesystem::remove(file);

		const auto before = all();
		Load();  // makes the file
		Check(std::filesystem::file_size(file) == kDefaults.size(), "a missing settings file is made");
		Load();  // reads it
		Check(all() == before, "the file has the same defaults as the code");
		Check(nextQuestKey && previousQuestKey && objectiveKey && nextQuestKey != previousQuestKey && objectiveKey != nextQuestKey && objectiveKey != previousQuestKey, "the three keys are different ones");
		std::filesystem::remove(file);
	}

	void SettingsValues()
	{
		using namespace Settings;
		for (const auto text : { L"1", L"on", L"True", L"YES", L"1 ; note", L"2" }) {
			Check(ParseToggle(text) == true, std::format("{} is on", Ascii(text)));
		}
		for (const auto text : { L"0", L"off", L"False", L"NO", L"0 ; note" }) {
			Check(ParseToggle(text) == false, std::format("{} is off", Ascii(text)));
		}
		for (const auto text : { L"", L"maybe", L"; 1" }) {
			Check(!ParseToggle(text), std::format("\"{}\" is neither on nor off", Ascii(text)));
		}
		for (const auto& [text, popup] : { std::pair{ L"Full", Popup::kFull }, { L"NAME", Popup::kName }, { L"none ; note", Popup::kNone }, { L"name;note", Popup::kName }, { L"1", Popup::kFull }, { L"off", Popup::kNone } }) {
			Check(ParsePopup(text) == popup, std::format("{} is {}", Ascii(text), NameOf(popup)));
		}
		for (const auto text : { L"", L"Names", L"Objective", L"; Full" }) {
			Check(!ParsePopup(text), std::format("\"{}\" is no kind of pop-up", Ascii(text)));
		}
		Check(ParseNumber(L"115%") == 115 && ParseNumber(L"-5") == -5 && ParseNumber(L"99999999999999") == 1'000'000, "numbers");
		Check(!ParseNumber(L"big") && !ParseNumber(L"") && !ParseNumber(L"-"), "words aren't numbers");

		Check(ParseColor(L"gold") == outlineColor, "Gold is the default color");
		Check(ParseColor(L"#F80") == ParseColor(L"ff8800") && ParseColor(L"Orange") == ParseColor(L"FF8800"), "Orange can be written three ways");
		Check(ParseColor(L"FFFFFF") == Color{ 1.0f, 1.0f, 1.0f, 1.0f } && ParseColor(L"Black") == Color{ 0.0f, 0.0f, 0.0f, 1.0f }, "white and black");
		for (const auto text : { L"None", L"Goldish", L"FF88", L"GG8800", L"" }) {
			Check(!ParseColor(text), std::format("\"{}\" isn't a color", Ascii(text)));
		}
		// Every color the file offers has to work.
		const auto comment = Find(Parse(kDefaults), "MAP", "OUTLINECOLOR")->comment;
		for (const auto name : { "Gold", "Yellow", "Orange", "Red", "Pink", "Purple", "Blue", "Cyan", "Green", "Black", "FF8800" }) {
			Check(comment.contains(name) && ParseColor(std::wstring(name, name + std::strlen(name))), std::format("{} is offered, and works", name));
		}
	}

	void Keys()
	{
		using Settings::KeyCode;
		Check(KeyCode(L"n") == 'N' && KeyCode(L"7") == '7' && KeyCode(L"F1") == 0x70 && KeyCode(L"f24") == 0x87, "letters, digits and F keys");
		Check(KeyCode(L"Num0") == 0x60 && KeyCode(L"NUM9") == 0x69 && KeyCode(L"PageUp") == 0x21 && KeyCode(L"Mouse4 ; note") == 0x05, "keys with names");
		for (const auto c : std::wstring_view{ L"[];',./\\-=" }) {  // their codes depend on the keyboard layout
			Check(KeyCode(std::wstring{ c }) != 0, std::format("the key {}", Ascii(std::wstring{ c })));
		}
		for (const auto text : { L"", L"None", L"F0", L"F25", L"F1x", L"Num", L"Space", L"!" }) {
			Check(KeyCode(text) == 0, std::format("\"{}\" is no key", Ascii(text)));
		}
	}

	// ---- the short objectives

	void Objectives()
	{
		using namespace Objective;
		std::map<std::uint64_t, std::string_view> byText;
		for (const auto& entry : kShort) {
			const auto  words = entry.objective;
			const auto  name = entry.key.substr(0, 60);
			const auto  plain = [](char a_char) { return a_char >= ' ' && a_char <= '~'; };
			const bool  isText = !entry.key.starts_with("LOC_");
			Check(Find(entry.key) == &entry && Trim(entry.key) == entry.key, std::format("{} is found by its key", name));
			Check(std::ranges::all_of(words, plain) && Trim(words) == words && !words.contains("  "), std::format("{}: plain letters, no stray spaces", name));
			Check(words.empty() || (words[0] >= 'A' && words[0] <= 'Z'), std::format("{}: starts with a capital", name));
			Check(!words.ends_with('.') && words.size() <= 80, std::format("{}: short, with no full stop", name));
			if (entry.textHash) {
				const auto [first, added] = byText.try_emplace(entry.textHash, words);
				Check(added || first->second == words, std::format("{}: the same text needs the same objective, or 0 for its hash", name));
				Check(!isText || Hash(std::wstring(entry.key.begin(), entry.key.end())) == entry.textHash, std::format("{}: the hash is its text's", name));
			}
		}
		Check(!Find("LOC_") && !Find("") && !Find("~"), "other keys aren't found");
		const auto known = std::ranges::find_if(kShort, [](const Short& a_entry) { return !a_entry.key.starts_with("LOC_") && a_entry.textHash; });
		const auto found = known != std::end(kShort) ? FindByText(std::wstring(known->key.begin(), known->key.end())) : nullptr;
		Check(found && found->objective == known->objective && !FindByText(L"Something else"), "an entry is found by its text");
	}

	void Languages()
	{
		using Objective::LooksEnglish;
		Check(LooksEnglish(L"I should speak to Jauffre.") && LooksEnglish(L"I must find it") && LooksEnglish(L"THE END"), "English is known by its words");
		for (const auto text : { L"Ich sollte mit Jauffre sprechen und ihm den Brief geben.", L"Je devrais parler \x00E0 Jauffre et lui donner la lettre.", L"Debo hablar con Jauffre y darle la carta.",
				 L"Devo parlare con Jauffre e dargli la lettera.", L"Eu devo falar com Jauffre e dar a carta.", L"Musz\x0119 porozmawia\x0107 z Jauffre i da\x0107 mu list.", L"\x30B8\x30E7\x30D5\x30EA\x3068\x8A71\x3055\x306A\x3051\x308C\x3070\x3002", L"" }) {
			Check(!LooksEnglish(text), "other languages aren't taken for English");
		}
		constexpr Objective::Short known{ "LOC_X", 5, "Speak to Jauffre" };
		Check(Objective::IsStillFor(known, L"I should speak to him.") && Objective::IsStillFor(known, L"LOC_X"), "a corrected English text keeps its objective, and so does a missing one");
		Check(!Objective::IsStillFor(known, L"Ich sollte mit ihm sprechen."), "a fan translation shows its own text");
	}

	// ---- long texts

	void LongTexts()
	{
		using namespace Objective;
		Check(Shorten(L"  Go   to\r\nChorrol. ") == L"Go to Chorrol.", "a short text stays, without stray spaces");
		const std::wstring story(200, L'a');
		Check(Shorten(story + L" happened. I should go home. Then sleep.") == L"I should go home. Then sleep.", "a long text keeps the whole sentences at its end");
		Check(Shorten(story).starts_with(L'\x2026') && Shorten(story).size() == kMaxLength + 1, "one endless word is cut");
		const std::wstring wide(100, L'\x5BFA');
		Check(Shorten(wide + L"\x3002" + L"\x5BFA\x9662\x3078\x884C\x304F\x3002") == L"\x5BFA\x9662\x3078\x884C\x304F\x3002", "Japanese sentences end without a space");

		// Words of many lengths: each line has to hold as many as fit, and no more.
		for (std::size_t step = 1; step <= 10; ++step) {
			std::wstring words;
			for (std::size_t i = 0; i < 60; ++i) {
				words += (i ? L" " : L"") + std::wstring(1 + i * step % 11, L'b');
			}
			auto        lines = Wrap(words);
			std::size_t before = kLineLength;  // the length of the line above
			for (const auto part : std::views::split(lines, L'\n')) {
				const std::wstring_view line{ part };
				const auto              firstWord = (std::min)(line.find(L' '), line.size());
				Check(firstWord > 0 && line.size() <= kLineLength, "no line is too long or starts with a space");
				Check(before + 1 + firstWord > kLineLength, "no line ends too early");
				before = line.size();
			}
			std::ranges::replace(lines, L'\n', L' ');
			Check(lines == words, "breaking a text into lines loses nothing");
		}
		const auto wrapped = Wrap(wide + L"\x3002");
		Check(wrapped.contains(L'\n') && !wrapped.contains(L"\n\x3002") && Width(std::wstring_view{ wrapped }.substr(0, wrapped.find(L'\n'))) <= kLineLength, "wide characters wrap too, but not just before a full stop");
	}

	// ---- messages

	void Messages()
	{
		float before = 0;
		for (std::size_t length = 0; length <= 300; ++length) {
			const auto seconds = Message::SecondsFor(std::wstring(length, L'a'));
			Check(Message::IsOurs(seconds) && seconds >= before && seconds >= 3.5f && seconds < 9.1f, std::format("a message with {} characters has a time of ours", length));
			before = seconds;
		}
		Check(before > 9.0f && Message::SecondsFor(std::wstring(60, L'\x5BFA')) > Message::SecondsFor(std::wstring(60, L'a')), "long texts stay longer, and so do Japanese ones");
		for (int hundredths = 0; hundredths <= 3000; ++hundredths) {
			Check(!Message::IsOurs(static_cast<float>(hundredths) / 100.0f), "the game's own messages aren't taken for ours");
		}

		Message::Expect({ .title = "A title the game never showed", .quest = 1, .why = Message::Why::kChanged, .sent = std::chrono::steady_clock::now() - std::chrono::minutes{ 1 } });
		Message::Expect({ .title = "", .quest = 2, .why = Message::Why::kSwitched });
		Check(Message::expected.size() == 2, "two are expected");
		Message::DropOld();
		Check(Message::expected.size() == 1 && Message::expected.front().quest == 2, "the old one is forgotten");
	}

	// ---- clicks where markers overlap

	// Clicks the same place again and again, with these quests there; gives what's tracked after each click.
	std::vector<int> Clicks(const std::vector<int>& a_quests, int a_tracked, std::size_t a_count, bool a_stops = true, std::chrono::seconds a_pause = std::chrono::seconds{ 1 })
	{
		Hover::Round                       round;
		std::chrono::steady_clock::time_point now{ std::chrono::hours{ 1 } };
		std::vector<int>                   result;
		while (result.size() < a_count) {
			auto order = a_quests;
			if (const auto first = std::ranges::find(order, a_tracked); first != order.end()) {
				std::ranges::rotate(order, first);  // as Hover::InOrder does
			}
			a_tracked = round.Next(order, a_tracked, a_stops, now += a_pause);
			result.push_back(a_tracked);
		}
		return result;
	}

	void OverlappingMarkers()
	{
		using List = std::vector<int>;
		Check(Clicks({ 7 }, 0, 3) == List{ 7, 0, 7 }, "one marker: on, off, on");
		Check(Clicks({ 7 }, 0, 3, false) == List{ 7, 7, 7 }, "one marker, without stopping");
		Check(Clicks({ 1, 2, 3 }, 0, 5) == List{ 1, 2, 3, 0, 1 }, "three markers: each in turn, then none");
		Check(Clicks({ 1, 2, 3 }, 2, 4) == List{ 3, 1, 0, 1 }, "starting from the tracked one");
		Check(Clicks({ 1, 2, 3 }, 9, 4) == List{ 1, 2, 3, 0 }, "starting from one that's elsewhere");
		Check(Clicks({ 1, 2, 3 }, 0, 6, false) == List{ 1, 2, 3, 1, 2, 3 }, "without stopping, round and round");
		Check(Clicks({ 1, 2 }, 0, 4, true, std::chrono::seconds{ 60 }) == List{ 1, 2, 1, 2 }, "slow clicks start over each time");
	}
}

int main()
{
	SettingsFile();
	Defaults();
	SettingsValues();
	Keys();
	Objectives();
	Languages();
	LongTexts();
	Messages();
	OverlappingMarkers();
	std::println("{} checks, {} wrong", checks, wrong);
	return wrong ? 1 : 0;
}

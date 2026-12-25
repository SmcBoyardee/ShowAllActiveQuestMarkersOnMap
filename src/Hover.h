#pragma once

// Makes quest markers react to the mouse on the world map and the local map.
//
// Every map icon widget holds several layouts in a switcher. The hover button and the name
// label exist only in the layout for ordinary places; a quest marker shows another layout
// (just the triangle) and is closed to the mouse. Right after the map creates a quest icon,
// this moves that icon's own, otherwise unused, button and label onto the triangle.
// The map already listens for hovering on every icon, so nothing else is needed. What the label
// says is filled in afterwards, from the icon's own hover event. Don't replace the map's
// OnIconHovered for that: UE4SS mods listen to it, and can't once its code pointer has changed.
//
// Clicking a quest marker sends the message the journal sends when a quest is clicked there.
// It normally carries the quest's place in the journal's list; ours carries the quest's own
// number on top of kClickedQuest, and the game side (main.cpp) tells the two apart.
//
// The tracked quest's marker has an outline in another color, and can be bigger. Where markers
// overlap, the label lists the quests there, and each click moves on to the next one in that list.

#include "UE/F/FLegacyMapMenuIconProperties.h"
#include "UE/F/FLegacyMapMenuQuestProperties.h"
#include "UE/F/FStaticConstructObjectParameters.h"
#include "UE/F/FUObjectArray.h"
#include "UE/F/FUObjectItem.h"
#include "UE/F/FWeakObjectPtr.h"

#include "Engine.h"
#include "Objective.h"
#include "Settings.h"

namespace Hover
{
	using Engine::Call;
	using Engine::Child;
	using Engine::Function;
	using Engine::Parent;
	using Engine::Variable;
	using Game::ReadAt;

	constexpr std::uint8_t kHitTestInvisible = 3;      // the mouse passes through this and everything inside
	constexpr std::uint8_t kSelfHitTestInvisible = 4;  // lets the mouse reach what's inside

	struct Layout  // FAnchorData
	{
		float  left, top, right, bottom;
		double minX, minY, maxX, maxY;
		double alignX, alignY;
	};
	static_assert(sizeof(Layout) == 0x40);

	struct CreatedParams  // OnIconCreated(icon, properties)
	{
		UE::UObject* icon;
		std::byte    data[sizeof(UE::FLegacyMapMenuIconProperties)];
	};
	static_assert(sizeof(CreatedParams) == 0x58);

	struct AddChildParams
	{
		UE::UObject* content;
		UE::UObject* slot;
	};

	// Returns nullptr on success, or what was missing. Nothing is changed unless everything was found.
	inline const char* MakeHoverable(UE::UObject* a_icon)
	{
		const auto switcher = Child(a_icon, "icon_switcher");
		const auto triangle = Child(a_icon, "quest_icon_filling");
		const auto button = Child(a_icon, "icon_button");
		const auto label = Child(a_icon, "map_popup");
		if (!switcher || !triangle || !button || !label) {
			return "icon parts";
		}
		const auto triangleSlot = Child(triangle, "Slot");
		const auto labelSlot = Child(label, "Slot");
		const auto canvas = Parent(triangle);
		if (!triangleSlot || !labelSlot || !canvas) {
			return "icon layout";
		}

		const auto getLayout = Function(triangleSlot, "GetLayout", sizeof(Layout));
		const auto setLayout = Function(triangleSlot, "SetLayout", sizeof(Layout));
		const auto getAutoSize = Function(triangleSlot, "GetAutoSize", 1);
		const auto setAutoSize = Function(triangleSlot, "SetAutoSize", 1);
		const auto addChild = Function(canvas, "AddChildToCanvas", sizeof(AddChildParams));
		const auto setVisibility = Function(switcher, "SetVisibility", 1);
		const auto getVisibility = Function(switcher, "GetVisibility", 1);
		if (!getLayout || !setLayout || !getAutoSize || !setAutoSize || !addChild || !setVisibility || !getVisibility) {
			return "interface functions";
		}
		if (labelSlot->GetClass() != triangleSlot->GetClass()) {
			return "label layout";
		}

		if (Parent(label) != canvas) {
			Layout buttonLayout{};
			Layout labelLayout{};
			bool   labelAutoSize = false;
			triangleSlot->ProcessEvent(getLayout, &buttonLayout);
			labelSlot->ProcessEvent(getLayout, &labelLayout);
			labelSlot->ProcessEvent(getAutoSize, &labelAutoSize);

			// The triangle's point touches the place it marks. Stop short of that,
			// so a town underneath can still be hovered and clicked.
			if (buttonLayout.minY == 0.0 && buttonLayout.maxY == 1.0) {
				buttonLayout.bottom += 12.0f;
			}
			AddChildParams buttonChild{ button, nullptr };
			canvas->ProcessEvent(addChild, &buttonChild);
			AddChildParams labelChild{ label, nullptr };
			canvas->ProcessEvent(addChild, &labelChild);
			if (!buttonChild.slot || !labelChild.slot) {
				return "new layout";
			}
			buttonChild.slot->ProcessEvent(setLayout, &buttonLayout);
			labelChild.slot->ProcessEvent(setLayout, &labelLayout);
			labelChild.slot->ProcessEvent(setAutoSize, &labelAutoSize);
		}

		// One closed layer is enough to keep the mouse out, so open every layer around the button.
		static bool logged = false;
		std::string layers;
		auto        widget = button;
		bool        reachedSwitcher = false;
		for (int depth = 0; widget && depth < 12; ++depth) {
			std::uint8_t visibility = 0;
			widget->ProcessEvent(getVisibility, &visibility);
			layers += std::format(" {}={}", depth, visibility);
			if (visibility == kHitTestInvisible) {
				visibility = kSelfHitTestInvisible;
				widget->ProcessEvent(setVisibility, &visibility);
				layers += ">4";
			}
			reachedSwitcher = reachedSwitcher || widget == switcher;
			widget = Parent(widget);
			if (reachedSwitcher) {
				break;
			}
		}
		if (!logged) {
			logged = true;
			REX::INFO("layers around the hover button, inside out:{}", layers);
		}
		return reachedSwitcher ? nullptr : "a path from the button to the icon";
	}

	inline bool IsQuestIcon(UE::UObject* a_icon)
	{
		const auto box = Parent(Child(a_icon, "icon_button"));
		return box && box == Parent(Child(a_icon, "quest_icon_filling"));
	}

	inline bool SetText(UE::UObject* a_widget, const std::wstring& a_text)
	{
		const auto function = Function(a_widget, "SetText", sizeof(UE::FText));
		if (function) {
			auto text = UE::FText::FromString(UE::FString{ a_text.c_str() });
			a_widget->ProcessEvent(function, &text);
		}
		return function;
	}

	// Give the objective's text its own size; it was copied from the title, with the title's.
	inline void ScaleFont(UE::UObject* a_text, float a_factor)
	{
		const auto font = Engine::Property(a_text->GetClass(), "Font");
		const auto type = font ? ReadAt<const void*>(font, Game::kPropertyStruct) : nullptr;
		if (!type || ReadAt<std::int32_t>(type, Game::kPropertiesSize) != ReadAt<std::int32_t>(font, Game::kPropertySize)) {
			return;
		}
		const auto size = Engine::Property(type, "Size");
		if (!size || ReadAt<std::int32_t>(size, Game::kPropertySize) != sizeof(float)) {
			return;
		}
		auto& value = *reinterpret_cast<float*>(reinterpret_cast<std::byte*>(a_text) + ReadAt<std::int32_t>(font, Game::kPropertyOffset) + ReadAt<std::int32_t>(size, Game::kPropertyOffset));
		if (value > 6.0f && value < 100.0f) {
			value *= a_factor;
		}
	}

	// The label holds one line of text in a frame. Put a column in the frame instead,
	// with that text at the top and a copy of it, usually smaller, for the objective, underneath.
	inline UE::UObject* AddObjectiveText(UE::UObject* a_label)
	{
		const auto title = Child(a_label, "MapWorldIcontext");
		const auto frame = Parent(title);
		const auto columnClass = Engine::Class(L"/Script/UMG.VerticalBox");
		if (!frame || !columnClass || !Function(title, "SetText", sizeof(UE::FText)) || !Function(frame, "SetContent", sizeof(AddChildParams))) {
			return nullptr;
		}

		UE::FStaticConstructObjectParameters columnParams{ columnClass };
		columnParams.outer = title->GetOuter();
		const auto column = UE::StaticConstructObject_Internal(columnParams);
		const auto addChild = Function(column, "AddChildToVerticalBox", sizeof(AddChildParams));
		if (!addChild) {
			return nullptr;
		}

		UE::FStaticConstructObjectParameters textParams{ title->GetClass() };
		textParams.outer = title->GetOuter();
		textParams.objectTemplate = title;
		const auto text = UE::StaticConstructObject_Internal(textParams);
		const auto textSlot = Variable(text, "Slot", 8);
		if (!textSlot) {
			return nullptr;
		}
		std::memset(textSlot, 0, 8);  // copied from the title; this one isn't placed anywhere yet
		ScaleFont(text, static_cast<float>(Settings::objectiveSize) / 100.0f);

		Call(frame, "SetContent", AddChildParams{ column, nullptr });
		for (const auto child : { title, text }) {
			AddChildParams params{ child, nullptr };
			column->ProcessEvent(addChild, &params);
			Call(child, "SetJustification", std::uint8_t{ 0 });  // left
		}
		Call(Child(text, "Slot"), "SetPadding", std::array{ 0.0f, 4.0f, 0.0f, 0.0f });
		return text;
	}

	// The objective text below the title, if this label already has one.
	inline UE::UObject* FindObjectiveText(UE::UObject* a_label)
	{
		const auto column = Parent(Child(a_label, "MapWorldIcontext"));
		const auto getCount = Function(column, "GetChildrenCount", sizeof(std::int32_t));
		struct
		{
			std::int32_t index{ 1 };
			UE::UObject* child{ nullptr };
		} params;
		const auto   getChild = Function(column, "GetChildAt", sizeof(params));
		std::int32_t count = 0;
		if (getCount && getChild) {
			column->ProcessEvent(getCount, &count);
			if (count == 2) {
				column->ProcessEvent(getChild, &params);
			}
		}
		return params.child;
	}

	struct Size  // FVector2D
	{
		double width{ 0.0 };
		double height{ 0.0 };
	};

	// How much of the label's background picture (T_map_icon_hover, 512x128) is the frame you
	// see. The rest is a soft shadow, mostly below it.
	constexpr double kFrameLeft = 36.0 / 512.0;
	constexpr double kFrameRight = 477.0 / 512.0;
	constexpr double kFrameTop = 12.0 / 128.0;
	constexpr double kFrameBottom = 68.0 / 128.0;

	// Size the picture so its visible frame fits around the text. Returns the picture's size,
	// or zero if nothing was changed.
	inline Size FitFrame(UE::UObject* a_text)
	{
		constexpr double kSpaceX = 20.0;
		constexpr double kSpaceTop = 10.0;
		constexpr double kSpaceBottom = 12.0;

		const auto column = Parent(a_text);
		const auto frame = Parent(column);
		const auto measure = Function(column, "ForceLayoutPrepass", 0);
		const auto getSize = Function(column, "GetDesiredSize", sizeof(Size));
		if (!measure || !getSize ||
			!Function(frame, "SetDesiredSizeScale", sizeof(Size)) || !Function(frame, "SetPadding", sizeof(float) * 4) ||
			!Function(frame, "SetHorizontalAlignment", 1) || !Function(frame, "SetVerticalAlignment", 1)) {
			return {};
		}

		Size text;
		column->ProcessEvent(measure, nullptr);
		column->ProcessEvent(getSize, &text);
		if (!(text.width > 1.0 && text.width < 3000.0 && text.height > 1.0 && text.height < 3000.0)) {
			return {};
		}

		const Size picture{
			(text.width + 2.0 * kSpaceX) / (kFrameRight - kFrameLeft),
			(text.height + kSpaceTop + kSpaceBottom) / (kFrameBottom - kFrameTop)
		};
		Call(frame, "SetDesiredSizeScale", Size{ 1.0, 1.0 });  // the game stretches it for a single line
		Call(frame, "SetHorizontalAlignment", std::uint8_t{ 1 });  // left
		Call(frame, "SetVerticalAlignment", std::uint8_t{ 1 });    // top
		Call(frame, "SetPadding", std::array{
									  static_cast<float>(picture.width * kFrameLeft + kSpaceX),
									  static_cast<float>(picture.height * kFrameTop + kSpaceTop),
									  static_cast<float>(picture.width * (1.0 - kFrameRight) + kSpaceX),
									  static_cast<float>(picture.height * (1.0 - kFrameBottom) + kSpaceBottom) });

		static bool logged = false;
		if (!logged) {
			logged = true;
			REX::INFO("label text {:.0f} x {:.0f}, frame picture {:.0f} x {:.0f}", text.width, text.height, picture.width, picture.height);
		}
		return picture;
	}

	inline const UE::FLegacyMapMenuIconProperties* Properties(UE::UObject* a_icon)
	{
		return reinterpret_cast<const UE::FLegacyMapMenuIconProperties*>(Variable(a_icon, "Properties", sizeof(UE::FLegacyMapMenuIconProperties)));
	}

	// The number of the quest an icon stands for, or 0.
	inline int QuestOf(UE::UObject* a_icon)
	{
		const auto properties = Properties(a_icon);
		return properties && properties->type == UE::ELegacyMapMenuIcon::Quest ? static_cast<int>(properties->playerRotation) : 0;
	}

	// Widgets of the same kind that share a widget's panel, itself included.
	inline std::vector<UE::UObject*> Siblings(UE::UObject* a_widget)
	{
		struct ChildParams
		{
			std::int32_t index{ 0 };
			UE::UObject* child{ nullptr };
		};
		std::vector<UE::UObject*> siblings;
		const auto                panel = Parent(a_widget);
		const auto                getCount = Function(panel, "GetChildrenCount", sizeof(std::int32_t));
		const auto                getChild = Function(panel, "GetChildAt", sizeof(ChildParams));
		std::int32_t              count = 0;
		if (getCount && getChild) {
			panel->ProcessEvent(getCount, &count);
		}
		for (std::int32_t i = 0; i < count && i < 5000; ++i) {
			ChildParams params{ i };
			panel->ProcessEvent(getChild, &params);
			if (params.child && params.child->GetClass() == a_widget->GetClass()) {
				siblings.push_back(params.child);
			}
		}
		return siblings;
	}

	// Every quest icon on the same map as this one, itself included.
	inline std::vector<UE::UObject*> QuestIcons(UE::UObject* a_icon)
	{
		std::vector<UE::UObject*> icons;
		for (const auto icon : Siblings(a_icon)) {
			if (QuestOf(icon) > 0) {
				icons.push_back(icon);
			}
		}
		return icons;
	}

	struct Area  // on the screen
	{
		double x{ 0.0 };
		double y{ 0.0 };
		double width{ 0.0 };
		double height{ 0.0 };
	};

	// Where a widget was last drawn; no width if that isn't known.
	inline Area WidgetArea(UE::UObject* a_widget)
	{
		const auto library = Engine::Object(L"/Script/UMG.Default__SlateBlueprintLibrary");
		const auto getGeometry = Function(a_widget, "GetCachedGeometry");
		const auto size = getGeometry ? (static_cast<std::size_t>(getGeometry->parmsSize) + 7) / 8 * 8 : 0;  // of FGeometry
		const auto toScreen = Function(library, "LocalToAbsolute", size + 32);
		const auto getSize = Function(library, "GetAbsoluteSize", size + 16);
		if (size < 0x20 || size > 0x80 || !toScreen || !getSize) {
			static bool logged = false;
			if (!std::exchange(logged, true)) {
				REX::ERROR("can't tell where markers are on the screen; overlapping ones won't be listed, and long labels may not fit");
			}
			return {};
		}
		alignas(16) std::byte params[0xC0]{};
		a_widget->ProcessEvent(getGeometry, params);
		library->ProcessEvent(getSize, params);
		Area area;
		area.width = ReadAt<double>(params, size);
		area.height = ReadAt<double>(params, size + 8);
		std::memset(params + size, 0, 32);
		library->ProcessEvent(toScreen, params);
		area.x = ReadAt<double>(params, size + 16);
		area.y = ReadAt<double>(params, size + 24);
		return area;
	}

	// The same for an icon's quest marker.
	inline Area AreaOf(UE::UObject* a_icon)
	{
		return WidgetArea(Parent(Child(a_icon, "quest_icon_filling")));  // its box, which never grows
	}

	// The same for the whole map the icon is on.
	inline Area MapAreaOf(UE::UObject* a_icon)
	{
		auto widget = a_icon;
		for (int depth = 0; depth < 32; ++depth) {
			const auto parent = Parent(widget);
			if (!parent) {
				break;
			}
			widget = parent;
		}
		return widget != a_icon ? WidgetArea(widget) : Area{};
	}

	// How far up to move something so its bottom is in view, without pushing its top out.
	constexpr double ShiftUp(double a_top, double a_height, double a_viewTop, double a_viewBottom)
	{
		return std::clamp(a_top + a_height - a_viewBottom, 0.0, (std::max)(a_top - a_viewTop, 0.0));
	}
	static_assert(ShiftUp(100.0, 50.0, 0.0, 1000.0) == 0.0);    // fits
	static_assert(ShiftUp(980.0, 50.0, 0.0, 1000.0) == 30.0);   // sticks out below
	static_assert(ShiftUp(980.0, 2000.0, 0.0, 1000.0) == 980.0);  // taller than the view: start at its top
	static_assert(ShiftUp(-10.0, 2000.0, 0.0, 1000.0) == 0.0);  // starts above it already

	// The quests whose markers overlap this one, itself included, by number, with one icon for each.
	// a_icons are all the quest icons on its map.
	using Pile = std::map<int, UE::UObject*>;

	inline Pile Overlapping(UE::UObject* a_icon, const std::vector<UE::UObject*>& a_icons)
	{
		constexpr double kClose = 0.6;  // of a marker's size
		Pile             pile{ { QuestOf(a_icon), a_icon } };
		const auto       here = Settings::overlappingMarkers ? AreaOf(a_icon) : Area{};
		if (!(here.width > 1.0 && here.height > 1.0)) {
			return pile;
		}
		for (const auto icon : a_icons) {
			const auto quest = QuestOf(icon);
			if (quest == QuestOf(a_icon)) {
				continue;
			}
			const auto area = AreaOf(icon);
			if (area.width > 1.0 && std::abs(area.x - here.x) < here.width * kClose && std::abs(area.y - here.y) < here.height * kClose) {
				pile.emplace(quest, icon);
			}
		}
		return pile;
	}

	// The same in the order that clicks go through them, starting at the tracked quest, or at this
	// icon's if none of them is tracked. The label lists them the same way.
	inline std::vector<UE::UObject*> InOrder(const Pile& a_pile, UE::UObject* a_icon)
	{
		auto first = a_pile.find(Objective::tracked);
		if (first == a_pile.end()) {
			first = a_pile.find(QuestOf(a_icon));
		}
		std::vector<UE::UObject*> result;
		for (auto it = first; it != a_pile.end(); ++it) {
			result.push_back(it->second);
		}
		for (auto it = a_pile.begin(); it != first; ++it) {
			result.push_back(it->second);
		}
		return result;
	}

	inline std::wstring TitleOf(UE::UObject* a_icon)
	{
		const auto properties = Properties(a_icon);
		return properties ? Engine::ToString(properties->name) : std::wstring{};
	}

	// Make the tracked quest's marker stand out.
	inline void Highlight(UE::UObject* a_icon)
	{
		using Settings::Color;

		const auto quest = QuestOf(a_icon);
		const auto filling = Child(a_icon, "quest_icon_filling");
		if ((!Settings::outline && Settings::trackedSize == 100) || !filling || quest <= 0) {
			return;
		}
		// The outline can't be found by name; it's the other picture next to the filling.
		UE::UObject* outline = nullptr;
		for (const auto picture : Siblings(filling)) {
			outline = picture != filling ? picture : outline;
		}
		const auto color = Variable(outline, "ColorAndOpacity", sizeof(Color));
		if (!color) {
			static bool logged = false;
			if (!std::exchange(logged, true)) {
				REX::ERROR("the tracked quest's marker can't be highlighted: {} not found", outline ? "its color was" : "the marker's outline was");
			}
			return;
		}
		static std::optional<Color> normal;  // from the first icon, before we've changed any
		if (!normal) {
			normal = ReadAt<Color>(color, 0);
			REX::INFO("marker outline color is {} {} {} {}", (*normal)[0], (*normal)[1], (*normal)[2], (*normal)[3]);
		}

		const bool tracked = quest == Objective::tracked;
		const auto scale = tracked ? Settings::trackedSize / 100.0 : 1.0;
		for (const auto part : { outline, filling }) {
			Call(part, "SetRenderTransformPivot", Size{ 0.5, 1.0 });  // grow from the point, which marks the place
			Call(part, "SetRenderScale", Size{ scale, scale });
		}
		Call(outline, "SetColorAndOpacity", tracked && Settings::outline ? Settings::outlineColor : *normal);
	}

	// Which map's outlines were drawn last, and for which tracked quest
	struct Drawn
	{
		const void* map{ nullptr };
		int         quest{ 0 };

		bool operator==(const Drawn&) const = default;
	};
	inline Drawn drawn;

	// Bring them up to date after a change of the tracked quest.
	inline void UpdateOutlines(UE::UObject* a_icon, const std::vector<UE::UObject*>& a_icons)
	{
		const Drawn now{ Parent(a_icon), Objective::tracked };
		if (drawn == now) {
			return;
		}
		for (const auto icon : a_icons) {
			if (const auto quest = QuestOf(icon); drawn.map != now.map || quest == drawn.quest || quest == now.quest) {
				Highlight(icon);
			}
		}
		drawn = now;
	}

	// Fill in an icon's label. a_here are the icons it's about, this one or one that overlaps it first.
	inline void ShowDetails(UE::UObject* a_icon, const std::vector<UE::UObject*>& a_here)
	{
		const auto label = Child(a_icon, "map_popup");
		if (!label || !Properties(a_icon)) {
			return;
		}

		const auto objectiveOf = [](UE::UObject* a_other) {
			return Settings::hoverObjectives ? Objective::Wrap(Objective::Text(QuestOf(a_other))) : std::wstring{};
		};
		constexpr std::size_t kMost = 6;  // more than this would make the label too tall
		auto                  objective = objectiveOf(a_here[0]);
		if (a_here.size() > 1) {
			SetText(Child(label, "MapWorldIcontext"), TitleOf(a_here[0]));
			for (std::size_t i = 1; i < (std::min)(a_here.size(), kMost); ++i) {
				const auto other = objectiveOf(a_here[i]);
				objective += (objective.empty() ? L"+ " : L"\n+ ") + TitleOf(a_here[i]) + (other.empty() ? L"" : L"\n" + other);
			}
			if (a_here.size() > kMost) {
				objective += std::format(L"\n+ {}{}", a_here.size() - kMost, Objective::InEnglish() ? L" more" : L"");
			}
		}
		auto       text = FindObjectiveText(label);
		if (!text) {
			text = AddObjectiveText(label);
		}
		Size picture;
		if (text) {
			SetText(text, objective);
			Call(text, "SetVisibility", objective.empty() ? std::uint8_t{ 1 } : kSelfHitTestInvisible);  // 1: takes no space
			picture = FitFrame(text);
		}
		static bool logged = false;
		if (!logged) {
			logged = true;
			REX::INFO("objective text: {} characters, {}, {}", objective.size(), text ? "shown" : "not shown", picture.width > 0.0 ? "frame fitted" : "frame not fitted");
		}

		// The label places itself on top of the icon; move its visible frame beside the triangle,
		// tops level. Its position counts from the middle of the left edge of a box 46 wide and
		// high, with the triangle drawn 20 above it.
		if (const auto rightOfIcon = Variable(label, "IsIconOnLeft", 1)) {
			constexpr double kBox = 46.0;
			constexpr double kTop = -43.0;
			constexpr double kMargin = 8.0;
			const auto       x = ReadAt<bool>(rightOfIcon, 0) ? 54.0 - picture.width * kFrameLeft : -8.0 + picture.width * (1.0 - kFrameRight);

			// A tall one low on the screen would run off it, so move that up.
			double     up = 0.0;
			const auto box = AreaOf(a_icon);
			const auto map = MapAreaOf(a_icon);
			if (picture.height > 0.0 && box.width > 1.0 && map.height > box.height) {
				const auto scale = box.width / kBox;
				const auto top = box.y + box.height / 2.0 + kTop * scale;
				const auto height = (picture.height * (kFrameBottom - kFrameTop) + kMargin) * scale;
				up = ShiftUp(top, height, map.y, map.y + map.height) / scale;
			}
			Call(Child(label, "Slot"), "SetPosition", std::array{ x, kTop - picture.height * kFrameTop - up });
		}
		Call(Child(a_icon, "Slot"), "SetZOrder", std::int32_t{ 50 });  // above other markers; the map restores it afterwards
	}

	constexpr std::int32_t   kClickedQuest = 0x51000000;
	constexpr std::int32_t   kStopTracking = 0xFFFF;  // in place of a quest's number
	inline std::atomic<bool> clickable{ false };      // the game side is ready for our clicks

	// The map menu's view model, noted whenever icons arrive. The game may throw it away later.
	inline UE::FWeakObjectPtr mapScreen;

	inline UE::UObject* MapScreen()
	{
		const auto [index, serial] = std::bit_cast<std::array<std::int32_t, 2>>(mapScreen);
		const auto item = serial ? UE::FUObjectArray::GetSingleton()->IndexToObject(index) : nullptr;
		return item && item->serialNumber == serial ? static_cast<UE::UObject*>(item->object) : nullptr;
	}

	// The map shows the active quest in a panel. The game never takes that down while the map
	// is open, so do it from here.
	inline void HideQuestPanel()
	{
		using Panel = std::array<std::byte, sizeof(UE::FLegacyMapMenuQuestProperties)>;
		const auto screen = MapScreen();
		const auto current = Variable(screen, "ActiveQuestData", sizeof(Panel));
		const auto set = Function(screen, "SetActiveQuestData", sizeof(Panel));
		if (!current || !set) {
			REX::ERROR("the map's quest panel can't be hidden");
			return;
		}
		alignas(8) Panel panel = ReadAt<Panel>(current, 0);  // the map screen makes its own copy
		panel[offsetof(UE::FLegacyMapMenuQuestProperties, isActive)] = std::byte{ 0 };
		screen->ProcessEvent(set, &panel);
	}

	// Where a click leads, from the quests that share a place in the order InOrder gives: a
	// quest's number, or 0 to stop tracking. It stops once each of them has had its turn, starting
	// from the one that was tracked before the first of these clicks. A click long after the last
	// one, perhaps on another visit to the map, starts over.
	class Round
	{
	public:
		using Time = std::chrono::steady_clock::time_point;

		int Next(const std::vector<int>& a_quests, int a_tracked, bool a_stops, Time a_now)
		{
			constexpr std::chrono::seconds kLong{ 20 };
			const bool                     late = a_now - std::exchange(when, a_now) > kLong;
			if (a_quests.front() != a_tracked) {
				first = last = a_quests.front();  // none of them is tracked yet
				return last;
			}
			if (late || last != a_tracked || std::ranges::find(a_quests, first) == a_quests.end()) {
				first = a_tracked;  // or it was tracked some other way, or at another place
			}
			const auto next = a_quests.size() > 1 ? a_quests[1] : a_tracked;
			last = next == first && a_stops ? 0 : next;
			return last;
		}

	private:
		int  first{ 0 };  // the quest this round started with
		int  last{ 0 };   // where the last click led
		Time when{};
	};

	// Gives whether it's the game that has to deal with this click.
	inline bool Clicked(UE::UObject* a_icon)
	{
		if (!clickable || QuestOf(a_icon) <= 0 || !IsQuestIcon(a_icon)) {
			return true;
		}
		static Round     round;
		const auto       icons = QuestIcons(a_icon);
		const auto       pile = Overlapping(a_icon, icons);
		std::vector<int> quests;
		for (const auto icon : InOrder(pile, a_icon)) {
			quests.push_back(QuestOf(icon));
		}
		const auto quest = round.Next(quests, Objective::tracked, Settings::clickAgainToStop, std::chrono::steady_clock::now());

		const auto screen = MapScreen();
		const auto send = Function(screen, "RegisterSendClickedQuest", sizeof(std::int32_t));
		if (!send) {
			REX::ERROR("a quest marker was clicked, but the map screen can't send it");
			return true;
		}
		Objective::tracked = quest;  // take it for granted; if the game refuses, it puts the old number back
		std::int32_t number = kClickedQuest + (quest ? quest : kStopTracking);
		screen->ProcessEvent(send, &number);
		Game::Contain("showing which quest was clicked", [&] {
			REX::INFO("clicked a quest marker; tracking quest number {}", quest);
			if (!quest) {
				HideQuestPanel();
			}
			UpdateOutlines(a_icon, icons);
			if (Settings::hoverLabels) {
				ShowDetails(a_icon, InOrder(pile, a_icon));
			}
		});
		return false;
	}

	inline Engine::Swap clicked;

	inline void OnClicked(UE::UObject* a_icon, UE::FFrame& a_stack, const void* a_result)
	{
		bool forGame = true;
		Game::Contain("a click on the map", [&] {
			const Engine::Memory memory;
			forGame = Clicked(a_icon);
		});
		if (forGame) {
			clicked.original(a_icon, a_stack, a_result);
		}
	}

	inline void Hovered(UE::UObject* a_icon)
	{
		if (!IsQuestIcon(a_icon)) {
			return;
		}
		const auto icons = QuestIcons(a_icon);
		UpdateOutlines(a_icon, icons);  // in case the game refused the last click

		constexpr std::uint8_t kCollapsed = 1;
		const auto             label = Child(a_icon, "map_popup");
		const auto             getVisibility = Function(label, "GetVisibility", 1);
		std::uint8_t           visibility = kCollapsed;
		if (getVisibility) {
			label->ProcessEvent(getVisibility, &visibility);
		}
		static bool logged = false;
		if (!std::exchange(logged, true)) {
			REX::INFO("the mouse reached a quest marker; its label's visibility is {}", visibility);
		}
		if (visibility == kCollapsed) {
			return;  // the map chose not to show it, as when a controller is in use
		}
		if (Settings::hoverLabels) {
			ShowDetails(a_icon, InOrder(Overlapping(a_icon, icons), a_icon));
		} else if (const auto hide = Function(a_icon, "HidePopup", 0)) {
			a_icon->ProcessEvent(hide, nullptr);
		}
	}

	inline Engine::Swap entered;

	// The game's part of this tells the map, which shows the icon's label, all before it returns.
	inline void OnMouseEntered(UE::UObject* a_icon, UE::FFrame& a_stack, const void* a_result)
	{
		entered.original(a_icon, a_stack, a_result);
		Game::Contain("the mouse reaching a marker", [&] {
			const Engine::Memory memory;
			Hovered(a_icon);
		});
	}

	inline void Watch(UE::UClass* a_class, const char* a_name, UE::FNativeFuncPtr a_ours, Engine::Swap& a_swap)
	{
		const auto function = a_class->FindFunctionByName(UE::FName{ a_name });
		if (function && function->GetOuter() == a_class && function->func) {
			Engine::Put(a_swap, function, a_ours, a_name);
		}
	}

	// A quest icon was put on the map.
	inline void Created(UE::UObject* a_icon)
	{
		Watch(a_icon->GetClass(), "BndEvt__WBP_LegacyMenu_MapIcon_icon_button_K2Node_ComponentBoundEvent_2_OnButtonHoverEvent__DelegateSignature", OnMouseEntered, entered);
		Watch(a_icon->GetClass(), "BndEvt__WBP_LegacyMenu_MapIcon_icon_button_K2Node_ComponentBoundEvent_4_OnButtonClickedEvent__DelegateSignature", OnClicked, clicked);
		Highlight(a_icon);
		if (const auto map = Parent(a_icon); drawn.map != map) {
			drawn = { map, Objective::tracked };
		}
		if (!Settings::hoverLabels && !Settings::clickToTrack) {
			return;
		}
		const auto         missing = MakeHoverable(a_icon);
		static const char* last = "";
		if (missing != last) {
			last = missing;
			if (missing) {
				REX::ERROR("quest icon can't be made hoverable, missing: {}", missing);
			} else {
				REX::INFO("quest icon made hoverable");
			}
		}
	}

	inline Engine::Swap created;

	inline void OnIconCreated(UE::UObject* a_map, UE::FFrame& a_stack, const void* a_result)
	{
		// Copy what we need first; the original consumes the call.
		UE::UObject* icon = nullptr;
		bool         wanted = false;
		if (a_stack.locals) {
			const auto params = reinterpret_cast<const CreatedParams*>(a_stack.locals);
			icon = params->icon;
			wanted = ReadAt<std::uint8_t>(params->data, offsetof(UE::FLegacyMapMenuIconProperties, type)) == static_cast<std::uint8_t>(UE::ELegacyMapMenuIcon::Quest) &&
			         ReadAt<bool>(params->data, offsetof(UE::FLegacyMapMenuIconProperties, isTargetable));
		}

		created.original(a_map, a_stack, a_result);

		if (icon && wanted) {
			Game::Contain("a new map icon", [&] {
				const Engine::Memory memory;
				Created(icon);
			});
		}
	}

	// Called before quest icons are made; the widget may load late or be reloaded.
	inline void Install()
	{
		const auto map = Engine::Class(L"/Game/UI/Original/GameMenuLayer/Map/WBP_Modern_MapWidget.WBP_Modern_MapWidget_C");
		const auto function = map ? map->FindFunctionByName(UE::FName{ "OnIconCreated" }) : nullptr;

		static const char* last = "";
		const auto         say = [&](const char* a_text) {
			if (a_text != last) {
				last = a_text;
				REX::INFO("{}", a_text);
			}
		};
		if (!map || !function) {
			say(map ? "map screen has no OnIconCreated" : "map screen not loaded yet; will try again next time");
			return;
		}
		if (function->GetOuter() != map || function->parmsSize != sizeof(CreatedParams) || !function->func) {
			say("OnIconCreated differs; markers will show without titles");
			return;
		}
		if (Engine::Put(created, function, OnIconCreated, "OnIconCreated")) {
			say("watching for new map icons");
		}
	}
}

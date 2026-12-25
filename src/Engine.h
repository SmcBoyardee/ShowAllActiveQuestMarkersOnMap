#pragma once

// Finds things in the game's interface by name: the variables and functions of its widgets, and
// calls them. Sizes are checked, so that a widget that has changed switches a feature off instead of
// crashing the game.

#include "UE/F/FFrame.h"
#include "UE/F/FText.h"
#include "UE/U/UClass.h"
#include "UE/U/UFunction.h"
#include "UE/U/UObject.h"
#include "UE/U/UObjectGlobals.h"

#include "Game.h"

namespace Engine
{
	using Game::ReadAt;

	// Following one click or one movement of the mouse looks for the same few names over and over.
	// While one of these exists, what was found is remembered. Never for longer: the game can throw
	// a widget's class away and put another in its place.
	class Memory
	{
	public:
		enum class Kind
		{
			kProperty,
			kFunction,
			kObject
		};

		Memory()
		{
			if (!current) {
				current = this;
			}
		}

		~Memory()
		{
			if (current == this) {
				current = nullptr;
			}
		}

		Memory(const Memory&) = delete;
		Memory& operator=(const Memory&) = delete;

		// What a_find gives for this name. Names are compared by address; they're all literals.
		template <class T, class F>
		static T* Recall(Kind a_kind, const void* a_in, const void* a_name, F a_find)
		{
			if (!current) {
				return a_find();
			}
			const std::tuple key{ a_kind, a_in, a_name };
			if (const auto it = current->found.find(key); it != current->found.end()) {
				return static_cast<T*>(it->second);
			}
			T* const result = a_find();
			current->found.emplace(key, result);
			return result;
		}

	private:
		std::map<std::tuple<Kind, const void*, const void*>, void*> found;

		static inline constinit thread_local Memory* current{ nullptr };
	};

	// A variable of a class or a struct, by name.
	inline const void* Property(const void* a_struct, const char* a_name)
	{
		return Memory::Recall<void>(Memory::Kind::kProperty, a_struct, a_name, [&] {
			const UE::FName name{ a_name };
			auto            property = ReadAt<void*>(a_struct, Game::kPropertyLink);
			while (property && ReadAt<UE::FName>(property, Game::kPropertyName) != name) {
				property = ReadAt<void*>(property, Game::kPropertyNext);
			}
			return property;
		});
	}

	// Where an object has a variable, only if it's exactly as big as we expect.
	inline std::byte* Variable(UE::UObject* a_object, const char* a_name, std::int32_t a_size)
	{
		const auto property = a_object ? Property(a_object->GetClass(), a_name) : nullptr;
		return property && ReadAt<std::int32_t>(property, Game::kPropertySize) == a_size ? reinterpret_cast<std::byte*>(a_object) + ReadAt<std::int32_t>(property, Game::kPropertyOffset) : nullptr;
	}

	// Another object that one of its variables points to.
	inline UE::UObject* Child(UE::UObject* a_object, const char* a_name)
	{
		const auto variable = Variable(a_object, a_name, 8);
		return variable ? ReadAt<UE::UObject*>(variable, 0) : nullptr;
	}

	// The panel a widget is in.
	inline UE::UObject* Parent(UE::UObject* a_widget)
	{
		return Child(Child(a_widget, "Slot"), "Parent");
	}

	inline UE::UFunction* Function(UE::UObject* a_object, const char* a_name)
	{
		const auto type = a_object ? a_object->GetClass() : nullptr;
		return type ? Memory::Recall<UE::UFunction>(Memory::Kind::kFunction, type, a_name, [&] { return type->FindFunctionByName(UE::FName{ a_name }); }) : nullptr;
	}

	// The same, only if its parameters are exactly as big as we expect.
	inline UE::UFunction* Function(UE::UObject* a_object, const char* a_name, std::size_t a_size)
	{
		const auto function = Function(a_object, a_name);
		return function && function->parmsSize == a_size ? function : nullptr;
	}

	// Gives whether it has such a function.
	template <class T>
	bool Call(UE::UObject* a_object, const char* a_name, T a_params)
	{
		const auto function = Function(a_object, a_name, sizeof(T));
		if (function) {
			a_object->ProcessEvent(function, &a_params);
		}
		return function;
	}

	// Something the game has loaded, by its path.
	inline UE::UObject* Object(const wchar_t* a_path)
	{
		return Memory::Recall<UE::UObject>(Memory::Kind::kObject, nullptr, a_path, [&] { return UE::StaticFindObject(nullptr, nullptr, a_path); });
	}

	inline UE::UClass* Class(const wchar_t* a_path)
	{
		return static_cast<UE::UClass*>(Object(a_path));
	}

	inline std::wstring ToString(const UE::FString& a_string)
	{
		const auto data = UE::GetData(a_string);
		return data && UE::GetNum(a_string) > 1 ? std::wstring{ data } : std::wstring{};
	}

	inline std::wstring ToString(const UE::FText& a_text)
	{
		return ToString(a_text.ToString());
	}

	// A widget's function that ours has taken the place of
	struct Swap
	{
		UE::FNativeFuncPtr             original{ nullptr };
		std::set<const UE::UFunction*> functions;       // a widget class can be loaded more than once
		bool                           taken{ false };  // another mod has put its own there since
	};

	// Only once for each function. If another mod takes one over after us, its function calls ours,
	// so taking it back would leave the two calling each other without end.
	inline bool Put(Swap& a_swap, UE::UFunction* a_function, UE::FNativeFuncPtr a_ours, const char* a_name)
	{
		if (a_function->func == a_ours) {
			return false;
		}
		if (a_function->func != a_swap.original && a_swap.functions.contains(a_function)) {
			if (!std::exchange(a_swap.taken, true)) {
				REX::INFO("another mod has taken over {} since; leaving it that way", a_name);
			}
			return false;
		}
		a_swap.functions.insert(a_function);
		a_swap.original = a_function->func;
		a_function->func = a_ours;
		return true;
	}
}

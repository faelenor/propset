#pragma once

// Opt-in UI and persistence metadata for propset::PropertySpec entries:
//   - Specializing Editable<Spec> exposes a property as an editable field (and marks it
//     persisted unless readOnly == true or persist == false).
//   - Specializing State<Spec> marks a property as persisted runtime state.
//   - Properties with neither specialization are runtime-only.

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <type_traits>

#include "propset/PropertySet.h"

namespace propset
{
    enum class Editor : uint8_t
    {
        Auto,     // Infer from value type and Field flags
        Slider,
        Number,
        Switch,
        Text,
        Password, // Masked string, never read back
        Choice,   // Enumerable choice from Field::options
        List,     // Container edited one element at a time
        ReadOnly, // Display-only value; never edited or persisted
        Custom,   // Application-defined editor (optionally identified via Field::customEditor)
    };

    // Display and persistence metadata attached to an Editable<Spec> specialization.
    struct Field
    {
        // Section/group heading (e.g. "General"); groups appear in declaration order.
        const char* group = nullptr;
        const char* label = nullptr;

        // Display suffix for numeric fields (e.g. "mm"); does not convert the stored value.
        const char* unit = nullptr;

        Editor editor = Editor::Auto;

        // Mask value and never read it back (selects Editor::Password).
        bool secret = false;

        // Display-only field (selects Editor::ReadOnly and excludes from persistence).
        bool readOnly = false;

        // Whether an editable field is persisted by the primary serializer.
        bool persist = true;

        // Newline-separated choices in display order (selects Editor::Choice).
        const char* options = nullptr;

        // Optional tag for Editor::Custom (e.g. "wifi", "color").
        const char* customEditor = nullptr;
    };

    // Specialize next to a PropertySpec to expose it as an editable field.
    // The const partial specialization keeps const-qualified and unqualified spec types equivalent.
    template <typename Spec>
    struct Editable;

    template <typename Spec>
    struct Editable<const Spec> : Editable<Spec> {};

    template <typename Spec>
    concept IsEditable = requires { Editable<std::remove_cvref_t<Spec>>::value; };

    // Specialize next to a PropertySpec (inheriting std::true_type) to mark it as persisted state.
    template <typename Spec>
    struct State : std::false_type {};

    template <typename Spec>
    struct State<const Spec> : State<Spec> {};

    template <typename Spec>
    concept IsState = State<std::remove_cvref_t<Spec>>::value;

    // Editable fields included in primary persistence (excludes read-only and persist=false).
    template <typename Spec>
    concept IsPersisted =
        IsEditable<Spec> &&
        !Editable<std::remove_cvref_t<Spec>>::value.readOnly &&
        Editable<std::remove_cvref_t<Spec>>::value.editor != Editor::ReadOnly &&
        Editable<std::remove_cvref_t<Spec>>::value.persist;

    template <typename Spec>
        requires IsEditable<Spec>
    constexpr bool IsRanged() noexcept
    {
        return IsRangeV<decltype(Spec::Validator)>;
    }

    template <typename Spec>
        requires IsEditable<Spec>
    constexpr bool HasOptions() noexcept
    {
        return Editable<Spec>::value.options != nullptr;
    }

    // Derived from resize() availability so add/remove UI only appears for dynamic containers.
    template <typename Spec>
        requires IsEditable<Spec>
    constexpr bool IsGrowable() noexcept
    {
        using T = std::remove_cvref_t<typename Spec::Type>;

        return requires (T& container, typename T::size_type count) { container.resize(count); };
    }

    // Resolves explicit Field overrides first, then falls back to the property's value type.
    template <typename Spec>
    constexpr Editor EditorFor() noexcept
    {
        using T = typename Spec::Type;

        if constexpr (IsEditable<Spec>)
        {
            if constexpr (Editable<Spec>::value.editor != Editor::Auto)
            {
                return Editable<Spec>::value.editor;
            }
            if constexpr (Editable<Spec>::value.readOnly)
            {
                return Editor::ReadOnly;
            }
            if constexpr (Editable<Spec>::value.secret)
            {
                return Editor::Password;
            }
            if constexpr (HasOptions<Spec>())
            {
                return Editor::Choice;
            }
        }

        if constexpr (std::is_same_v<T, bool>)
        {
            return Editor::Switch;
        }
        else if constexpr (std::is_same_v<T, std::string>)
        {
            return Editor::Text;
        }
        else
        {
            return Editor::Number;
        }
    }

    constexpr const char* EditorName(Editor editor) noexcept
    {
        switch (editor)
        {
            case Editor::Auto:     return "auto";
            case Editor::Slider:   return "slider";
            case Editor::Number:   return "number";
            case Editor::Switch:   return "switch";
            case Editor::Text:     return "text";
            case Editor::Password: return "password";
            case Editor::Choice:   return "choice";
            case Editor::List:     return "list";
            case Editor::ReadOnly: return "readonly";
            case Editor::Custom:   return "custom";
        }

        return "?";
    }

    namespace Detail
    {
        template <typename Fn, typename Spec>
        constexpr void VisitEditable(Fn& fn, size_t& count)
        {
            if constexpr (IsEditable<Spec>)
            {
                ++count;
                fn(Spec{}, Editable<Spec>::value, EditorFor<Spec>());
            }
            else
            {
                (void)fn;
                (void)count;
            }
        }

        template <typename Fn, typename Spec>
        constexpr void VisitPersisted(Fn& fn, size_t& count)
        {
            if constexpr (IsPersisted<Spec>)
            {
                ++count;
                fn(Spec{});
            }
            else
            {
                (void)fn;
                (void)count;
            }
        }

        template <typename Fn, typename Spec>
        constexpr void VisitState(Fn& fn, size_t& count)
        {
            if constexpr (IsState<Spec>)
            {
                ++count;
                fn(Spec{});
            }
            else
            {
                (void)fn;
                (void)count;
            }
        }

        template <typename Tuple>
        struct SpecWalker;

        template <typename... Specs>
        struct SpecWalker<std::tuple<Specs...>>
        {
            static constexpr size_t CountEditable() noexcept
            {
                return ((IsEditable<Specs> ? size_t{1} : size_t{0}) + ... + size_t{0});
            }

            static constexpr size_t CountPersisted() noexcept
            {
                return ((IsPersisted<Specs> ? size_t{1} : size_t{0}) + ... + size_t{0});
            }

            static constexpr size_t CountState() noexcept
            {
                return ((IsState<Specs> ? size_t{1} : size_t{0}) + ... + size_t{0});
            }

            template <typename Fn>
            static constexpr size_t Walk(Fn& fn)
            {
                size_t count = 0;
                (VisitEditable<Fn, Specs>(fn, count), ...);
                return count;
            }

            template <typename Fn>
            static constexpr size_t WalkPersisted(Fn& fn)
            {
                size_t count = 0;
                (VisitPersisted<Fn, Specs>(fn, count), ...);
                return count;
            }

            template <typename Fn>
            static constexpr size_t WalkState(Fn& fn)
            {
                size_t count = 0;
                (VisitState<Fn, Specs>(fn, count), ...);
                return count;
            }
        };
    }

    template <typename Store>
    constexpr size_t EditableCount() noexcept
    {
        return Detail::SpecWalker<typename Store::SpecList>::CountEditable();
    }

    template <typename Store>
    constexpr size_t PersistedCount() noexcept
    {
        return Detail::SpecWalker<typename Store::SpecList>::CountPersisted();
    }

    template <typename Store>
    constexpr size_t StateCount() noexcept
    {
        return Detail::SpecWalker<typename Store::SpecList>::CountState();
    }

    // Visits each editable spec in declaration order via fn(spec, field, editor).
    template <typename Store, typename Fn>
    constexpr size_t ForEachEditable(Fn&& fn)
    {
        return Detail::SpecWalker<typename Store::SpecList>::Walk(fn);
    }

    // Visits each persisted spec in declaration order via fn(spec).
    template <typename Store, typename Fn>
    constexpr size_t ForEachPersisted(Fn&& fn)
    {
        return Detail::SpecWalker<typename Store::SpecList>::WalkPersisted(fn);
    }

    // Visits each persisted state spec in declaration order via fn(spec).
    template <typename Store, typename Fn>
    constexpr size_t ForEachState(Fn&& fn)
    {
        return Detail::SpecWalker<typename Store::SpecList>::WalkState(fn);
    }
}

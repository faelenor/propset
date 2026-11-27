#pragma once

#include <tuple>
#include <type_traits>

#include "propset/PropertySet.h"

namespace propset
{
    namespace Detail
    {
        template <typename SpecList>
        struct StoreFromSpecList;

        template <typename... Specs>
        struct StoreFromSpecList<std::tuple<Specs...>>
        {
            using Type = PropertySet<Specs...>;
        };
    }

    // Strongly-typed property section built from a tuple of PropertySpec types.
    template <typename SpecList>
    struct Section
    {
        using Store = typename Detail::StoreFromSpecList<SpecList>::Type;
        inline static Store Properties{};

        template <ConstString Key>
        using SpecType = std::remove_cvref_t<std::tuple_element_t<
            Store::template IndexOf<Key>(),
            typename Store::SpecList
        >>;

        template <ConstString Key>
        inline static constexpr SpecType<Key> Spec{};

        template <ConstString Key>
        static decltype(auto) Get()
        {
            return Properties.template Get<Key>();
        }

        template <ConstString Key, typename T>
        static bool Set(const T& value)
        {
            return Properties.template Set<Key>(value);
        }
    };
}

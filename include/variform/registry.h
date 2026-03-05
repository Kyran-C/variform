#pragma once

#include <memory>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "meta/list.h"
#include "meta/string.h"
#include "common/id.h"
#include "common/maybe.h"
#include "common/debugging.h"

namespace lunar::variform
{

// mapping from type T to an enum value
template< typename T, auto type_tag >
struct Type_Registration
{
	using Type_Enum = decltype( type_tag );
	using Type = T;

	static constexpr
	auto get_type_tag()
	  -> Type_Enum
	{
		return type_tag;
	}

	static constexpr
	void visit_type( auto func )
	{
		func.template operator()< Type >();
	}
};

template< typename T, auto type_tag, meta::String name >
struct Named_Type_Registration : Type_Registration< T, type_tag >
{
	static constexpr
	auto get_name()
	  -> std::string_view
	{
		return{ name.value };
	}
};

template< typename >
struct Type_Registry;

template< typename... Ts >
struct Type_Registry< meta::list< Ts... > >
{
	// the list of registrations
	using Registrations = meta::list< Ts... >;

	// the type of the enum used to represent registered types
	using Type_Enum = typename Registrations::head::Type_Enum;

	template< typename Func_T >
	static constexpr
	void visit_type( Type_Enum type_tag, Func_T&& func )
	{
		(void)
		( ( Ts::get_type_tag() == type_tag 
				? ( Ts::visit_type( std::forward< Func_T >( func ) ), false )
				: true
		  ) && ... );
	}

	auto get_type_name( Type_Enum type_tag )
	  -> std::string_view
	{
		std::string_view result;

		(void)
		( ( Ts::get_type_tag() == type_tag
				? ( ( result = Ts::get_name() ), false )
				: true
		  ) && ... );

		return result;
	}
};

} // namespace lunar

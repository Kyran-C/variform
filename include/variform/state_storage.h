#pragma once

#include <algorithm>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "common/algo.h"
#include "common/forward.h"
#include "common/id.h"
#include "common/maybe.h"
#include "common/debugging.h"
#include "meta/extract_arguments.h"
#include "meta/index_of.h"
#include "meta/lambda.h"
#include "meta/map.h"
#include "meta/apply.h"
#include "meta/visit.h"
#include "meta/assertion_fail.h"

#include "variform/registry.h"

namespace lunar::variform
{

// Storage for a particular state type
template< typename State_Registration_T >
class State_Storage
{
public:
	using State_T = typename State_Registration_T::Type;

	using Storage_T = std::vector< std::pair< ID_Type, std::unique_ptr< State_T > > >;


	auto operator[]( ID_Type entity_id )
	  -> Maybe_Ref< State_T >
	{
		return
			find_if(
				_storage,
				[=]( auto& pair )
				{
					return pair.first == entity_id;
				}
			).map(
				[]( auto&& pair )
				{
					return Ref{ *( pair->second.get() ) };
				}
			);
	}

	template< typename... Args_T >
	auto emplace( ID_Type entity_id, Args_T&&... args )
	  -> Ref< State_T >
	{
		assert( entity_is_not_already_stored( entity_id ) );

		auto& element =
			_storage.emplace_back(
				entity_id,
				std::make_unique< State_T >( FWD( args )... )
			);

		return { *element.second.get() };
	}

	auto add( ID_Type entity_id, std::unique_ptr< State_T > state )
	  -> Ref< State_T >
	{
		assert( entity_is_not_already_stored( entity_id ) );

		_storage.push_back( { entity_id, std::move( state ) } );

		auto& element = _storage.back();

		return { *element.second.get() };
	}

	void remove( ID_Type entity_id )
	{
		auto found =
			std::find_if(
				_storage.begin(),
				_storage.end(),
				[=]( auto& pair )
				{
					return pair.first == entity_id;
				}
			);

		if( found != _storage.end() )
			_storage.erase( found );
	}

	void for_each_state( auto func )
	{
		for( auto&[ entity_id, p_state ] : _storage )
		{
			func( entity_id, *p_state );
		}
	}

private:

	auto entity_is_not_already_stored( ID_Type entity_id ) const
	  -> bool
	{
		return
			std::ranges::find_if( _storage,
				[ = ]( auto& pair )
				{
					return pair.first == entity_id;
				}
			) == _storage.end();
	}

	Storage_T _storage;
};

template< meta::specialization_of_template< Type_Registry > State_Registry_T >
struct Mixed_State_Storage
{
	using Registry_T = State_Registry_T;
	using Registrations = typename Registry_T::Registrations;

	// create a meta list of State_Storage<> for each registered type
	using Storage_Entries =
		meta::map_t<
			meta::apply< State_Storage >::template impl,
			Registrations
		>;

	using Storage_T = typename meta::extract_arguments< Storage_Entries >
					::template into< std::tuple >;

	// tuple of State_Storage<> objects for each registered type
	Storage_T _storage;

	// create a meta list of each type
	using Registered_Types = 
		meta::map_t<
			meta::Lambda<
				[]< typename T >()
				{
					return typename T::Type{};
				}
			>::template Eval,
			Registrations
		>;

	// entity id -> type index
	using Type_Index = std::pair< ID_Type, size_t >;

	// tracks the type of a particular entity
	std::vector< Type_Index > type_indices;

	template< meta::Matching_Any< Registered_Types > T >
	static constexpr
	auto index_of_type()
	{
		return meta::index_of< Registered_Types >
				::template value< T >;
	}

	template< meta::Matching_Any< Registered_Types > T >
	auto register_state( ID_Type entity_id, std::unique_ptr< T > state )
	{
		assert( entity_id > 0u ); // entity ids start at 1

		static constexpr
		auto index = index_of_type< T >();

		type_indices.emplace_back( entity_id, index );

		auto& storage = storage_for_type< T >();
		return storage.add( entity_id, std::move( state ) );
	}

	template< meta::Matching_Any< Registered_Types > T, typename... Args >
	auto emplace_state( ID_Type entity_id, Args&&... args )
	{
		assert( entity_id > 0u ); // entity ids start at 1

		static constexpr
		auto index = index_of_type< T >();

		type_indices.emplace_back( entity_id, index );

		auto& storage = storage_for_type< T >();
		return storage.emplace( entity_id, FWD( args )... );
	}

	template< meta::Matching_Any< Registered_Types > T >
	void deregister_state( ID_Type entity_id )
	{
		debug::println( "Deregistering state ", entity_id );
		auto& storage = storage_for_type< T >();
		storage.remove( entity_id );
		clear_type_index_for( entity_id );
	}

	void deregister_state( ID_Type entity_id )
	{
		using Type_Enum = typename Registry_T::Type_Enum;
		auto&[ _, index ] = type_index_for( entity_id );
		auto type_tag = ( Type_Enum )index;

		Registry_T::visit_type( type_tag,
			[&]< typename T >()
			{
				deregister_state< T >( entity_id );
			});
	}

	auto type_index_for( ID_Type entity_id )
	  -> Maybe_Ref< Type_Index >
	{
		assert( entity_id > 0u ); // entity ids start at 1

		return find_if( type_indices,
				[=]( auto& p )
				{
					return p.first == entity_id;
				});
	}

	// zero the type index for a deregistered entity
	void clear_type_index_for( ID_Type entity_id )
	{
		type_index_for( entity_id )
			.map(
				[]( auto type_index )
				{
					auto&[ id, type ] = *type_index;
					id = 0;
					type = 0;
				}
			);
	}

	// delete the type indices for any entities that have been deregistered
	void flush_type_indices()
	{
		std::ranges::remove_if( type_indices,
				[]( auto p )
				{
					auto&[ entity_id, type ] = p;

					// entity ids start at 1, so this entry has been marked for deletion
					return entity_id == 0u
						&& type == 0u;
				}
			);
	}

	auto visit_storage_for_entity( ID_Type entity_id, auto&& func )
	{
		auto type_index = type_index_for( entity_id )->second;

		meta::visit_nth< Registered_Types >
			::with( type_index,
				[ =, this, func = FWD( func ) ]
				< size_t, typename State_Type >()
				{
					auto& storage_for_type = this->storage_for_type< State_Type >();
					auto state = storage_for_type[ entity_id ];

					assert( state );
					func( **state );
				}
			);
	}

	template< meta::Matching_Any< Registered_Types > T >
	auto storage_for_type()
	  -> auto&
	{
		static constexpr
		auto index = index_of_type< T >();

		return std::get< index >( _storage );
	}
};

}

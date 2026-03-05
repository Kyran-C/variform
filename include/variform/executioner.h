#pragma once

#include <tuple>
#include <memory>
#include <vector>

#include "state_storage.h"

namespace lunar::variform
{

// Maintains a queue of entities waiting to be deleted and batch destroys them
class Executioner
{
	using Pending_List = std::vector< std::pair< size_t, ID_Type > >;

	struct Impl_Base
	{
		virtual
		~Impl_Base()
		{}

		virtual
		void flush() = 0;
	};

	template< typename Storage_T >
	struct Impl : Impl_Base
	{
		using Registry_T = typename Storage_T::Registry_T;

		Impl( Storage_T& storage, Pending_List& pending )
			: _storage{ storage }
			, _pending{ pending }
		{}

		void flush() override
		{
			// sort our pending list by type for cache friendliness
			populate_type_indices();
			sort_by_type();
			debug::println( "Executioner pending list size: ", _pending.size() );

			auto next = _pending.begin();

			// deregister all entities that are pending deletion
			while( next != _pending.end() )
			{
				auto type_index = next->first;
				debug::println( "Executing states at index: ", type_index );

				using Type_Enum = typename Registry_T::Type_Enum;
				auto type_tag = ( Type_Enum )type_index;

				Registry_T::visit_type( type_tag,
					[&]< typename T >()
					{
						do
						{
							auto entity_id = next->second;
							debug::println( "Executing state with id: ", entity_id );
							_storage.template deregister_state< T >( entity_id );
							++next;
						}
						while( next->first == type_index );
					}
				);
			}

			// delete all the type indices for the deregistered entities
			_storage.flush_type_indices();
		}

	private:

		void sort_by_type()
		{
			std::sort( _pending.begin(), _pending.end(),
				[]( auto& a, auto& b )
				{
					return a.first < b.first;
				}
			);
		}

		void populate_type_indices()
		{
			for( auto&[ type, entity_id ] : _pending )
			{
				if( type == 0u )
					type = _storage.type_index_for( entity_id )->second;
			}
		}

		Storage_T& _storage;
		Pending_List& _pending;
	};

public:

	template< typename Storage_T >
	Executioner( Storage_T& storage )
		: _pending()
		, _impl( new Impl( storage, _pending ) )
	{
	}

	// queue an entity for deletion
	void push( ID_Type entity_id )
	{
		assert( entity_id > 0u ); // entity ids start at 1

		// we default to the first type index, we'll look up the correct one when flushing
		_pending.emplace_back( 0u, entity_id );
	}

	// delete all pending entities' states
	void flush()
	{
		debug::println( "Executioner list length: ", _pending.size() );
		_impl->flush();
	}

private:

	Pending_List _pending;
	std::unique_ptr< Impl_Base > _impl;
};


}

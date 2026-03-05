# Variform

Type registry and heterogeneous state storage.

Assign enum values to types and dispatch on them at runtime.

Depends on [meta](https://github.com/Kyran-C/meta) and [common](https://github.com/Kyran-C/common)

Link or clone to `/external`


```cpp
enum class Types
{
    foo,
    bar
};

class Foo
{};

class Bar
{};

// each type gets assigned to an enum value in a non-intrusive way
using Type_Registrations = meta::list<
    Type_Registration< Foo, foo >,
    Type_Registration< Bar, bar >
>;

using Registry = Type_Registry< Type_Registrations >;

// let's say you have a function that deserializes saved states
auto[ type_tag, data ] = deserialize( "state.json" );

// no need for a big ugly switch statement at each call site
Registry::visit_type( type_tag,
    [ & ]< typename Type >()
    {
        auto state =
            get_factory_for< Type >()
                .create_from_data( data );
        // ...
    }
);
```

All the relationships are contained in the registry rather than being injected into the types.
The same enum value can map to different types for different subsystems.


```cpp
Mixed_State_Storage< Registry > storage;
Counter entity_counter{};

storage.emplace_state< Foo >( entity_counter.next() );
storage.emplace_state< Bar >( entity_counter.next() );

// suppose we forget the type of each entity, or we're in a different part of the codebase...
// the storage remembers the type index of each entity id, so we can recover the proper type
storage.visit_storage_for_entity( 1,
    [ & ]< typename State_T >
    ( State_T& state )
    {
        do_something_with_state( state );
        do_something_for_type< State_T >();
    }
);

// if we do know the state type, we can access it directly
storage.storage_for_type< Bar >()[ 2 ]->do_something_with_bar();

// or we can iterate through all states of a particular type
storage.storage_for_type< Foo >().for_each_state(
    []( ID_Type entity_id, Foo& state )
    {
        state.do_something();
    }
);
```

We don't want to force every part of the codebase to have knowledge of the exact state types...
Since it's not cheap to look up and remove each entity's state one-by-one, we might want to batch delete.
The executioner is a type-erased queue of entities that are pending deletion.
```cpp
auto executioner = Executioner( storage );

// let's say we have a process graph, where each node's state is kept in storage
graph.for_each_node(
    [ & ]( ID_Type entity_id )
    {
        if( should_remove( entity_id ) )
        {
            executioner.push( entity_id ); // mark the entity state for deletion
            graph.remove_node( entity_id );
        }
    }
);

// the nodes have been pruned from the graph, but the realtime thread might still be accessing the old state
auto new_process_graph = graph.rebuild();
send_graph_to_realtime_thread( std::move( new_process_graph ) );

// now it's safe to actually delete the states
executioner.flush();
```
Our graph code doesn't need to care about the nodes' state types. It just receives a reference to the executioner, and can queue objects for deletion by using their id.
Once it's safe to clean up the states, the executioner batch destroys them in a type-safe way.


# Guillaume Architecture

Guillaume is organized around an entity-component-system model so UI state,
presentation, and interaction logic stay separate.

## Module Layout

```mermaid
graph TD
    App[Application] --> SM[SceneManager]
    App --> EB[EventBus]
    App --> SR[SystemRegistry]
    App --> Engine[Engine]

    SM --> Scene[Scene]
    Scene --> ER[EntityRegistry]
    Scene --> CR[ComponentRegistry]

    SR --> Systems[Systems]
    Systems --> ER
    Systems --> CR

    EB --> Systems
    Engine --> EB

    Scene --> LS[LocalStorage]
    Scene --> SS[SessionStorage]
```

- **Application** owns the engine, scene manager, event bus, and system
  registry, and drives the main loop.
- **SceneManager** owns the registered scenes and handles transitions.
- **Scene** owns an entity registry and a component registry.
- **Systems** read components and traverse entities each frame.
- **EventBus** routes typed events to subscribed listeners and systems.
- **Storage** (`LocalStorage`/`SessionStorage`) provides key-value persistence.

## Frame Lifecycle

```mermaid
sequenceDiagram
    participant App as Application
    participant Engine
    participant SM as SceneManager
    participant SR as SystemRegistry

    loop each frame
        App->>Engine: pollEvents()
        App->>Engine: clear()
        App->>Engine: update()
        App->>SR: run phases (Event, Measure, Layout, Render)
        App->>SM: reset component changed flags
        App->>SM: processSceneTransition()
        App->>Engine: present()
    end
```

The main loop is single-threaded: input → update → render → present.

## Scene Transition Flow

```mermaid
flowchart LR
    A[Active scene requests switch] --> B{Next scene registered?}
    B -- No --> E[Log error + throw]
    B -- Yes --> C[Call onExit on current scene]
    C --> D[Set active scene type]
    D --> F[Call onEnter on new scene]
```

## How the ECS Is Used

Guillaume stores state the ECS way and composes UI the widget way:

- **Components** are plain state (`Bound`, `Transform`, `Color`, `Layout`,
  interaction flags…), stored per type in the scene's
  `ecs::ComponentRegistry`. Storage for a component type is created the first
  time it is added; there is no central list to register a new component in.
- **Systems** own everything that happens every frame for a kind of
  component: input hit-testing, measuring, layout, rendering. Each system
  declares the components it needs and a phase. Render systems consult
  `ComponentRegistry::hasChanged` and skip the upload when nothing changed,
  relying on the per-frame `resetChangedFlags`.
- **Entities are thin facades.** An entity class such as `Button` or
  `NavigationDrawer` holds no state and no rule. It creates its components
  and child entities, and its setters write components and call the
  system's static functions so a change is visible at once. The framework
  never calls back into an entity: `ecs::System::routine` only calls the
  system's `update(identifier)`.

Every widget of the library follows this shape. A system can be driven on a
bare identifier with the right components, which is how the system tests
under `tests/sources/systems/` work.

### Widget shape and how to add one

`Divider` is the reference. It is split in three:

| Piece | File | Holds |
|---|---|---|
| `components::Divider` | `components/divider.hpp` | Every piece of state: variant, length, thickness, inset, color, origin pose. |
| `systems::Divider` | `systems/divider.hpp` | Every rule: it turns the configuration into `Transform`, `Bound`, `Line` and `Color`, each frame in the Measure phase. |
| `entities::Divider` | `entities/divider.hpp` | No fields and no `update()`. A facade whose setters write the component, kept so existing code compiles. |

`systems/test_divider.cpp` drives the system on a bare identifier with five
components and no `entities::Divider` object at all.

To write a widget (this is also how the existing ones were migrated):

1. Move each member field of the entity class into a `components::X`
   configuration component. Setters compare before writing and call
   `setHasChanged(true)`, so an unchanged value never marks the entity dirty.
2. Move the body of `update()`, `applyGeometry()`, `applyStyleState()` and
   friends into `systems::X`, as a static `apply(registry, identifier)` that
   reads and writes components only, plus an `update()` override that calls
   it. Pick the phase by what it produces: Measure for intrinsic size, Layout
   for child placement, Event for state driven by input.
3. Register the system in `sources/systems/core_systems.cpp`.
4. Reduce the entity class to a facade: add `components::X` to its
   `EntityFiller` list, make each setter write the component and call
   `systems::X::apply` (so the result is visible immediately while a scene is
   being built). Its constructors are private; a static `create()` constructs
   it and calls its private `build()`, which creates the child entities.
5. Test the system on bare identifiers, without the entity class.

A setter that needs a child follows the same rule: it creates the child,
records its identifier in the component, and calls the system's `apply()`
before returning, so the child exists and is laid out when the setter
returns. The creation is guarded by the invalid identifier recorded in the
component, so each child is built once; a later call only updates its text
or style. The builder remains the cheaper path when composing a widget from
scratch, because it creates all the children in a single pass.

Widgets with children read the tree from `components::Hierarchy` (parent
identifier, child identifiers, layer). Every entity built on a component
registry has one, and `ecs::Entity::setParent()` keeps it up to date, so a
system can place children or compute depth from identifiers without the
entity object. Systems treat it as read-only.

The ownership tree and the parent hierarchy are the same tree. A
`ParentEntity` is both an entity and a registry: `EntityRegistry::addEntity`
on it makes the child its hierarchy child and sets its layer, and
`ecs::Entity::setParent()` on it transfers ownership to it. Removing a
parent therefore removes its children, traversal follows hierarchy order,
and scene-level operations treat only entities without a hierarchy parent as
roots. `EntityRegistryContainer` and `Scene` are not entities, so the
entities they own directly are roots: adding to one detaches any hierarchy
parent and resets the layer. Both `addEntity()` and `setParentIdentifier()`
reject a link that would create a cycle.

Containers such as `entities::SurfaceBase` and `entities::View` own their
children as `ParentEntity` and record their identifiers in
`components::Layout`; ownership is what makes removal, scene teardown and
per-frame traversal work.

`entities::SurfaceBase`, the base of 20 widgets, already follows this: it has
no configuration of its own (Transform, Color, Borders and Layout are the
state), `systems::Layout` arranges its children, and it overrides neither
`initialize()` nor `update()` (neither exists any more). `entities::Surface` is a facade over
`components::SurfaceTone` / `systems::SurfaceTone`.

`Checkbox`, `RadioButton` and `Switch` are the reference for widgets with
children and input. On top of the recipe above:

- The component stores child identifiers, never entity pointers.
- The system has a static `install(registry, identifier)` that adds the
  interaction components and wires handlers capturing the registry and the
  identifier (not `this`), and static actions such as `toggle`.
- The facade's private `build()` only creates the child entities. It needs
  `shared_from_this()`, so `create()` calls it right after construction; it
  holds no rule.

The button family shows how a class hierarchy with virtual hooks maps to
components: `components::Button` + `systems::Button` carry what `ButtonBase`
shared (input, toggle, callbacks), and each subclass became a variant
component and system (`CommonButton`, `IconButton`, `FloatingActionButton`,
`ExtendedFloatingActionButton`). The variant system registers its static
`apply` in `components::Button` as the restyle function, which replaces the
virtual `applyStyleState()` / `applyGeometry()` calls.

What remains of the entity classes:

- A static `create()` and a private `build()`, only to create child entities
  (that needs `shared_from_this()`, and a system cannot create entities).
  Widgets are never half-built: there is no public constructor and no
  `initialize()` to remember.

A widget that rebuilds its children removes the previous ones with
`ecs::EntityRegistry::removeEntity()` / `clearEntities()`, which also deletes
their components and unlinks them from `components::Hierarchy`.

`tests/sources/test_frame_loop.cpp` runs every widget through the real
phases on a mock engine and checks that each one settles: after a few frames,
a frame marks no component as changed.

The facades are deliberate. Systems own the rules and run on bare
identifiers, so the ECS does not depend on the classes; an `entities::X` class
holds no state and only builds and configures its components and child
entities, which keeps the public API and the examples readable. Turning the
classes into free functions such as `entities::makeX()` would rewrite the
public widget API, the entity tests and every caller without behavioural gain,
so it is a possible future API redesign, not a requirement of the ECS.

## Patterns Used

| Pattern | Where | Role |
|---|---|---|
| Facade | `Application` | One entry point over engine, scenes, events and systems. |
| Bridge | `utility::Engine` | Platform rendering and input behind an interface the consumer implements. |
| State | `Scene` + `SceneManager` | One active scene; every switch goes through `onExit()` / `onEnter()`. |
| Observer | `event::EventBus`, `event::EventSubscriber` | Engine events fan out to subscribed systems. |
| Strategy | `ecs::LevelOrderTraveler`, `ecs::ReverseLevelOrderTraveler` | Each phase picks its tree traversal order. |
| Template Method | `ecs::System::routine` (`prepare` / `update` / `cleanup`), `EntityBuilderBase::buildEntity` | Fixed skeleton, per-type hooks. |
| Builder | `entities::X::Builder` | Fluent configuration of an entity before it is registered; `makeXxx()` presets cover the common cases. |

## Where Things Are Registered

- **Core systems** are listed once, in `sources/systems/core_systems.cpp`
  (`systems::registerCoreSystems`). `Application` only calls it.
- **Sources** are listed explicitly in `cmake/Sources.cmake` and tests in
  `tests/CMakeLists.txt`; there is no `file(GLOB)`.
- **Style lookups** for the button family live in
  `entities/button_style.hpp` and `entities/fab_style.hpp` as one table row per
  size or variant.
- **Theme tokens** are read through the free accessors in `theme.hpp`
  (`getActiveColor`, `getShapeRadius`, …), which resolve against
  `getActiveTheme()`. Replace it with `setActiveTheme()` before building a
  scene.

## Design Goal

Keep the UI framework composable enough for complex interfaces while keeping
the public API small and predictable.

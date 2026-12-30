# Idiomatic Munin

**A component owns its presentation.** Its parent allocates its size and
position. Within that space the component decides how to present its state,
including how to arrange any children it owns. The same rule applies to a
button, a group of controls and a whole page.

## Design a reactive component

Start with what the user can do and what can change while the user is idle.
Identify the state the component needs to draw itself. Bind to models for
application data that can change independently. Keep local interaction state,
such as a highlight or a draft, in the component that handles the interaction.
Use ordinary properties for simple configuration.

Follow both sources of change through the component:

1. A binding reports a model change, or the component receives input through
   the event mechanism.
2. Update the affected presentation state. Reconcile local state with new
   data so observers see a consistent result. A binding can read current
   model values directly without maintaining a second copy.
3. Emit the notifications that describe the change. For example, emit
   `on_preferred_size_changed()` if the preferred size changed, or
   `on_cursor_position_changed()` if the cursor moved.
4. A visible change usually ends with `on_redraw()` for the affected region.
   When a child already supplies the notification through the composite,
   let it propagate once.

Draw from current state whenever asked. The caller should never have to
request a refresh to finish an update.

## Separate player intent from shared state

Consider a party choosing a destination. Each player can browse the choices
independently. The component owns the local highlight. A read-only application
model supplies the available destinations and the party's confirmed destination,
which may still be undecided.

| What happens | How the component responds |
| --- | --- |
| The player moves the highlight | Move the local highlight and request a redraw of the affected rows. Leave the confirmed marker alone. |
| The player presses Enter | Emit a signal such as `on_destination_requested(id)`. The confirmed marker stays bound to the model. |
| The model publishes a new destination | Move the confirmed marker, even if another player initiated the change. Preserve the local highlight if it is still valid. |
| The highlighted destination disappears | Reconcile the highlight with the remaining choices. Clear it if none remain. Emit no player intent. |

The UI can express intent only by signalling it. It cannot write to the
application model. The application decides whose request counts. A party
leader might choose, or the party might vote. Both policies can publish the
same confirmed destination through the same model. If players need to see
voting progress, expose that information in the model too.

Test the two directions independently. With the model held fixed, pressing
Enter should emit one request and leave the confirmed destination unchanged.
With no input, publishing a new destination should update the display without
emitting a request.

### Anticipate the response to an intent

A component can predict the effect of an intent in its local presentation.
When a second activation would accidentally repeat an action, it should
guard against that immediately.

For example, mark the requested destination as pending **before** emitting
the signal. A connected handler may respond synchronously. Show a pending
indicator and ignore duplicate activations of that choice while the request
is outstanding. Keep the confirmed marker bound to the model.

Clear the prediction when the application reports the matching outcome.
On rejection, remove the indicator and allow another attempt. An accepted
vote can also clear the indicator while the party is still undecided.
Waiting for the confirmed destination to change would leave the control
stuck in both cases.

Test two quick activations with the response delayed. Expect one request,
then verify that a rejection allows the player to try again.

## Choose how to compose the component

For each region, find a control that already handles the interaction. Then
decide who needs to know about its children.

| What do you need? | Start here | What Munin supplies |
| --- | --- | --- |
| Enter text, choose an item or invoke an action | [edit](../include/munin/edit.hpp), [list](../include/munin/list.hpp), [button](../include/munin/button.hpp) | Editing, selection or activation |
| Arrange existing controls once | [view, rows and columns](../include/munin/view.hpp) | A container with a layout. Use centred, padded and spacer for placement and margins. |
| Let callers change the child set | [container](../include/munin/container.hpp) | Public add_component and remove_component. Keep the container returned by view. |
| Give a group its own behaviour or public interface | [composite_component](../include/munin/composite_component.hpp) | A private container, protected set_layout and add_component, and delegation of component operations |
| Decorate or scroll existing content | [framed_component](../include/munin/framed_component.hpp), [scroll_pane](../include/munin/scroll_pane.hpp), [viewport](../include/munin/viewport.hpp) | A frame around a child, scrolling with a frame, or a clipped view of content |
| Draw a surface with its own coordinate system | [basic_component](../include/munin/basic_component.hpp) and [render_surface](../include/munin/render_surface.hpp) | Component defaults and a drawing target. Supply the content-specific sizing, drawing and input. |

## Supplying models to child components

Give each component the smallest coherent set of facts it needs. A composite
supplies those facts to its immediate children when it establishes their
bindings. It need only know each child's public contract. The application
model can describe the player's surroundings without describing the layout
of the page.

For example, a game page can give a room component the room name and
occupants. The room component decides to show a title with an occupant count
and a roster. The page need never know that the roster is a list.

- **Pass through** an existing model if it already satisfies the child's
  contract. A layout wrapper alone needs no new model.
- **Select** a field when the child needs only part of the data.
- **Transform or combine** facts where the component owns the presentation
  decision. The room component formats its title. The application determines
  which occupants the player can see.

Here is the binding step from the [room example](../examples/publication_models/content.hpp).
Given the example's `room` publication root, both children can observe
read-only projections:

```cpp
auto roster = munin::make_list_from_model(
    munin::derive(room, &room_data::occupants));

auto title = munin::make_titled_frame_from_model(
    munin::derive(room, [](room_data const &data) {
        return terminalpp::string(
            data.name + " (" + std::to_string(data.occupants.size()) + ")");
    }));
```

When someone arrives, both model values are current before either observer
runs. The page has no update sequence to manage.

**Keep related projections in one publication.** Today
[`munin::derive`](../include/munin/publication_model.hpp) takes a publication
root. Its read-only result cannot itself be passed to `derive`. If the room
is part of a larger publication, compose the field selections in each
projection from that root. Keep the projection functions with the component
that owns the presentation decision. Avoid copying each change into a new
writable model inside a callback. Observers could then see a new count
alongside an old roster.

In the other direction, translate a child's signal when the composite can
give it meaning. For example, an occupants component can handle a button's
`on_click` by emitting an interaction request with the highlighted occupant's
stable identifier. Keep those identifiers alongside the display names when
interaction is supported. Forward a signal unchanged when it already
expresses the intent the parent needs.

## From a form to a command prompt

If a page owns the draft and the submit action, it can keep the handles
it needs and hand the whole form to its parent.

```cpp
auto draft = munin::make_edit();
auto send = munin::make_button("Send");
auto form = munin::columns(draft, send);
```

Now suppose the prompt supports command history. Even on a single page,
the prompt can own history navigation and draft restoration. Give the prompt
one public operation for restoring a draft and one event for submission.
Keep the edit private. Here is the construction and draft part of that design.

```cpp
class command_prompt : public munin::composite_component
{
public:
    command_prompt()
    {
        set_layout(munin::make_compass_layout());
        add_component(draft_, munin::compass_layout::heading::centre);
    }

    void restore_draft(terminalpp::string const &text)
    {
        draft_->set_text(text);
    }

private:
    std::shared_ptr<munin::edit> draft_ = munin::make_edit();
};
```

Use [compass_layout](../include/munin/compass_layout.hpp) to give the edit
the remaining space. A layout hint follows the child it describes, both
in `add_component` and in `view`. A whole `view` can itself be a child.

For history and submission, override `do_event` in the prompt. Consume
history keys there and emit the submission event with `draft_->get_text()`
on Enter. Pass every other event once to
`munin::composite_component::do_event(event, context)`. Sending it directly
to the edit as well would risk inserting a character twice. Leave drawing,
focus, cursor and preferred size to the base. Its
[implementation](../src/composite_component.cpp) also forwards notifications
from the inner container.

## Move presentation decisions into the component

Look for a page update function that clears a container, chooses between an
empty message and a table, fills rows and restores focus. Those operations
describe how a single region behaves. Give that region a component of its own.

1. Put the existing layout and child handles inside a `composite_component`.
   Let the page place the component as a unit.
2. Bind the component to the records model. Let it choose the empty or
   populated presentation and preserve relevant interaction state across
   updates. Keep unaffected children alive.
3. Expose meaningful signals such as a request to open a record. Connect
   them to application operations at the page boundary.
4. Remove the page's refresh path. Check that a model update alone changes
   the visible records and leaves an unrelated draft intact.

The page can now use the records component without knowing it contains a
table. A static arrangement of independent controls can remain a simple
`view`.

## Follow a working example

- **Page shortcuts and custom drawing.** Read [paint_app](../examples/paint/src/paint_app.cpp)
  alongside [paint_canvas](../examples/paint/src/paint_canvas.cpp). The app
  places the palette west, the canvas centre and a hint south. It consumes
  Q and forwards other input. A prompt must let printable Q reach the edit.
  See the [app tests](../examples/paint/test/paint_app_test.cpp) and
  [composite delegation tests](../test/src/composite_component/composite_component_test.cpp).
- **A control built from other controls.** Compare [button](../src/button.cpp)
  with [framed_component](../src/framed_component.cpp). Check which events
  each handles and what it exposes through `do_to_json`. Test the public
  behaviour, including focus and cursor position, without reaching into children.
- **Updates without key presses.** Follow [passive models](../examples/passive_models/content.hpp)
  for presentation data and [publication models](../examples/publication_models/content.hpp)
  for a title and roster that must agree during callbacks. Keep the prompt
  alive across room updates so the draft survives.

To find further precedents, search from the Munin root. Check the public
header for the contract and the tests for behaviour at the boundaries.

```sh
rg 'public .*composite_component' include examples
rg 'set_layout\(|add_component\(|composite_component::do_event' src examples
rg 'make_.*_from_model|on_click\(' examples
```

# Idiomatic Munin

Start with what the user can do. For each region of the screen, find a
control that already handles the interaction. Then decide who needs to know
about its children. That decision usually determines the shape of the code.

| What do you need? | Start here | What Munin supplies |
| --- | --- | --- |
| Enter text, choose an item or invoke an action | [edit](../include/munin/edit.hpp), [list](../include/munin/list.hpp), [button](../include/munin/button.hpp) | Editing, selection or activation |
| Arrange existing controls once | [view, rows and columns](../include/munin/view.hpp) | A container with a layout. Use centred, padded and spacer for placement and margins. |
| Let callers change the child set | [container](../include/munin/container.hpp) | Public add_component and remove_component. Keep the container returned by view. |
| Give a group its own behaviour or public interface | [composite_component](../include/munin/composite_component.hpp) | A private container, protected set_layout and add_component, and delegation of component operations |
| Decorate or scroll existing content | [framed_component](../include/munin/framed_component.hpp), [scroll_pane](../include/munin/scroll_pane.hpp), [viewport](../include/munin/viewport.hpp) | A frame around a child, scrolling with a frame, or a clipped view of content |
| Draw a surface with its own coordinate system | [basic_component](../include/munin/basic_component.hpp) and [render_surface](../include/munin/render_surface.hpp) | Component defaults and a drawing target. Supply the content-specific sizing, drawing and input. |

## From a form to a reusable prompt

If a page owns the draft and the submit action, it can keep the handles
it needs and hand the whole form to its parent.

```cpp
auto draft = munin::make_edit();
auto send = munin::make_button("Send");
auto form = munin::columns(draft, send);
```

Now suppose several pages need the same command history. Give the prompt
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

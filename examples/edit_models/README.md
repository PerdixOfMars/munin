# Shared line editors

Build and run the `edit_models` example. Type in either line and use Tab to
switch focus. Each line keeps its own caret. **Clear shared draft** empties
the document. **Detach second line** keeps the second line editable with its
current text, even when the shared draft changes again.

```cpp
#include <munin/edit.hpp>
#include <munin/text_document.hpp>

auto draft = munin::make_text_document("look", 80);
auto first = munin::make_edit_from_document(draft);
auto second = munin::make_edit() | munin::with_text_document(draft);
```

- Typing, insertion, Backspace and Delete edit the bound document. A change
  in retained elements or outstanding excess emits one `on_text_changed` per
  bound editor. Each Backspace first cancels one excess element.
- `draft->replace(text)` and `draft->clear()` update all bound editors.
  An equal document state produces no notification. Each editor clamps its
  caret and adjusts its visible range independently.
- `second->set_text(text)` and `second->clear()` always give the second
  editor fresh private text, retaining the current limit and legacy signals.
  Call `second->set_text_document(draft)` to rejoin and adopt its limit.
- Enter emits `on_accept` on the receiving editor every time. Check
  `overflowed()` before using its text. Model updates never submit input.
- Work on the UI thread. A shared document queues nested writes until the
  current notification finishes. Private edits remain synchronous.
- Password editors have no document binding. Use `take_secret()` to transfer
  a complete password. An overflowing password remains available for correction.

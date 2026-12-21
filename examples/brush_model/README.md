# Brush model

Build the `brush_model` target with `MUNIN_WITH_EXAMPLES=ON` and run it in a mouse-enabled terminal. Click **Red X** or **Green Y** to tile the centre with that character and colour. Resize the terminal to see the brush fill its new bounds. Click **OK** to exit.

[The content](content.hpp) uses one `munin::view` call. Both buttons keep a writable `value_model<brush_pattern>`. The brush retains a read-only source through `with_model`. No button needs a reference to the brush.

## Binding a pattern

```cpp
auto source = munin::make_model(munin::brush_pattern{"AB", "C"});
auto first = munin::make_brush_from_model(source);
auto second = munin::make_brush() | munin::with_model(source);

source->set({"XY"});
first->set_pattern("XY");
source->set({"#"}); // Only second follows.
first->set_model(source); // Immediately displays # again.
```

Every raw setter replaces the receiving brush's binding with a constant, even for equal data. Calling `set_pattern()` restores a single space. Empty patterns and empty rows draw whitespace.

## Implementing a source

Derive from `munin::model<T>` and implement `do_snapshot()` and `do_observe()`. Supply a non-null immutable snapshot that remains valid while a reader holds it. Subscribe without firing an initial callback. Publish on the host's serial UI context, install the new snapshot before notifying observers and honour disconnection. The binding synchronises immediately and owns the subscription until replacement or destruction.

A null source throws `std::invalid_argument`. A null snapshot throws `std::logic_error`. Either failure during initial validation preserves the previous binding.

`value_model<T>::set` publishes every assignment without requiring equality comparison. Writes made during notification wait until that publication completes.

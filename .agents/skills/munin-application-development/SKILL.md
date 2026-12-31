---
name: munin-application-development
description: Use when designing, implementing, refactoring or reviewing C++ terminal applications built with Munin. Covers composing pages, extending controls, dispatching input, observing application state and coordinating layout and repainting in consuming projects.
---

# Build an application with Munin

Start with the user interaction. Trace one input to an application request and one application update back to the affected controls. Include updates that arrive without input. Identify which object owns each value and how long each subscription lives.

Check the Munin version the application actually builds against. Read the relevant public headers and a nearby application example before choosing factories, signals or overrides. Older applications may implement controls now supplied by Munin. Keep application changes within the public API and follow the consuming project's conventions.

## Compose the page

Before proposing a new class, use [Idiomatic Munin](../../../doc/idiomatic-munin.md) to find a helper and a working example. In a design, name the helper for each region and explain which behaviour the application still needs to supply.

Sketch the component tree, including who receives spare space, what scrolls, and what remains visible on a small terminal. Choose the simplest technique that satisfies the behaviour.

1. Configure a standard control. Check `make_edit`, `make_list`, `make_button` and `make_text_area` before implementing equivalents.
2. Compose controls with `munin::view`, layouts and decorators. Look for `rows`, `centred`, `padded` and `spacer` for forms. Let frames own decoration and scroll panes own viewport behaviour.
3. Derive from `munin::composite_component` for a named group with private children or local behaviour. Use protected `set_layout` and `add_component` as in `paint_app`. Keep a `munin::container` when callers need to add or remove children directly.
4. Override only the missing behaviour on a suitable extensible component. Preserve inherited contracts for focus, size, dispatch and drawing.
5. Draw a custom component when the content has its own spatial rules, such as a tactical map. Confine coordinate arithmetic and glyph generation to that component. Keep adjacent menus, logs and forms in the surrounding layout.

For a chat page, put a framed roster in the north of a compass layout, a scrolling transcript in the centre and a command prompt in the south. The transcript absorbs spare height. A roster that needs width-dependent pagination can change its own rendering without changing the page.

When reviewing a screen assembled from strings, look for regions that need independent focus, sizing, scrolling or input. Extract those regions first. Keep a simple static label simple. Flag recurring gaps in the public API separately from the application change.

Review a composite from its parent's perspective. Could someone familiar with a button predict how to construct, configure, bind and observe a whole form? Start with a factory, configuration such as `with_id`, typed model bindings through `with_model` and named signals for user decisions. Keep the child hierarchy private.

Try removing each additional public operation. Does the parent use it to submit a request through a child, read data for another view, rearrange private children or capture a restoration callback? Check whether a model binding, a signal or an inherited component contract already serves that need. Keep operations intrinsic to the component's role, such as restoring a draft.

## Preserve semantic identity

Give each component instance a stable role for its lifetime. Before reusing it, ask whether Hugin should still find the same control by the same semantic ID after the change. Choose IDs that describe the role independently of the displayed text.

Localising a Connect button changes its label and preserves its role. Offering Disconnect introduces a different action. Give it a distinct instance and ID, even if it occupies the same space. Reuse component types, factories and models across roles.

## Translate input into intent

Connect existing signals before intercepting raw keys. Handle each gesture at the lowest level that understands it. A prompt wrapping `munin::edit` can handle Enter for submission and Up and Down for history. Forward unhandled events once through `munin::composite_component::do_event(event, context)`. Leave editing, focus traversal, mouse capture and click synthesis to Munin.

Expose a semantic event such as `on_command(text)` or `on_character_selected(id)`. Let the page or shell translate that into an application request. Keep domain decisions with the application. If a request can fail, represent pending input separately and apply the actual outcome when it arrives.

When a button, shortcut and typed command express the same intention, trace each path to their common owner. Connect each path independently to the shared operation. Keep gesture handling local and put request admission, duplicate prevention, pending state and outcome reconciliation where all paths meet. Avoid routing a command through a button or form just to reuse its request handling.

Delay the response and repeat the request through a different input path. Check that only one request is outstanding and that a refusal permits retry. Also check that a synchronous response leaves the next legitimate request available.

## Connect views to their data

Let each component own its presentation state, such as size and position. Its associated models own its content and other modelled state. Prefer updating models directly in new application code. Public component functions that change modelled state must be thin wrappers around the corresponding model operations. Retain these wrappers for backwards compatibility without keeping a second copy of the state.

Use the same model operations for user interaction and programmatic changes. For example, a scrollbar click, Page Down and an application request to scroll should all update the same `bounded_range` so the viewport and scrollbar stay in sync.

When multiple views consume the same data, changes arrive independently, or intermediate pages merely forward setters, expose current state and change notifications from an application-owned presentation model. Use the project's existing mechanisms. A local model is sufficient.

Trace data flowing up through child getters and notifications. If a parent or sibling needs it independently, bind each consumer to the model that owns it. A roster, action group and footer can use different projections of one publication. Hiding or removing the action group should leave the footer able to show current information. Keep presentation decisions local when only one component needs them.

| State | Owner | On update |
| --- | --- | --- |
| Occupants, messages, available targets | Application or its presentation model | Apply the supplied facts in order |
| Focus, draft text, selection, scroll position | View or interaction controller | Preserve valid choices and reconcile invalid ones |
| Formatted labels, visible tiles, action hints | View or adapter | Derive from current facts, interaction and allocated size |

For a roster, connect the view to the occupants source and immediately populate it from the current value on the same serial UI context. Convert occupants to display names at the binding. A page opened after a join then shows the correct roster without asking the shell to replay events. Preserve selection by stable identity when names or ordering change.

Own the connection alongside the view or binding. Use a scoped connection when appropriate. Disconnect before destroying callback targets, and guard or cancel already queued callbacks separately. Avoid ownership cycles. Marshal external updates onto the UI's serial execution context before touching components.

## Publish coherent changes

Distinguish three kinds of delivery.

- Deliver meaningful events in order, including repeated identical messages and rejected actions that leave state unchanged.
- Follow the source's publication contract. [`value_model::set`](../../../include/munin/value_model.hpp) publishes every assignment. An equal value can reassert a refusal after the player has edited and resubmitted a form. For a source that promises only changed values, compare all fields relevant to its observers.
- Coalesce redundant requests to paint the resulting state.

When one update affects several values, install them all before invoking observers. A move that spends the last action point must expose the new position and remaining points together. Prefer one coherent snapshot where convenient. With separate observable values, use this application-side pattern in pseudocode.

```text
next = derive(current, update)
changed = replace_all_without_notifying(next)
reconcile_interaction(next)
notify_changed_values(changed)
deliver_outcome(update)
```

Here the application supplies the operations. Preserve the application's delivery contract and avoid delivering an outcome twice if its update callback already carries it. Queue reentrant updates if they could interrupt a batch. Immutable snapshots help when observers need the previous state. A persistent event history is optional.

## Let Munin present the result

Reuse existing controls while their semantic roles remain stable. Preserve valid focus, input and scroll position across ordinary refreshes. When a role or layout structure changes, replace only the affected controls or subtree.

For custom drawing, respect the allocated bounds and requested region, including tiny or empty areas. Invalidate affected regions with `on_redraw` and signal `on_preferred_size_changed` when the preferred size changes. Account for old content when text shrinks. Keep drawing free of model mutations and terminal I/O.

Let the window or host coordinate layout, cursor updates and terminal output. Where scheduling is available, accumulate invalidations and schedule one pending repaint per window. Clear the pending flag before painting so a fresh invalidation can schedule the next frame. Ensure queued work is safe after page replacement or disconnection.

## Verify the behaviour

Choose tests that exercise the change using the application's existing harness.

- Submit once by keyboard and by click where supported. Verify ordinary editing, focus traversal and unhandled input still work.
- Open a page after data arrives, then change the model without pressing a key. Check that unrelated changes preserve a draft or selection and a disappearing target is handled.
- Observe related fields from the first callback. Verify they already agree. Deliver two identical outcomes and check both survive a coalesced repaint.
- Check that Hugin can find a relabelled control by its original ID. When one action replaces another, verify that only the new action is available in that location under its own ID.
- Make the same change through user input, a direct model operation and any compatibility setter. Check that the model and all bound views agree after each change.
- Shrink and expand the terminal. Check clipping, stale cells, scrolling, focus and cursor placement.
- Replace or close a page with work pending. Verify no stale callbacks or duplicate subscriptions remain.

Report which behaviours were checked and any missing runtime coverage.

# Input events

Input has three element families:

| Family | Reads |
|--------|-------|
| `Pressed`, `Released`, `Active`, `Inactive` | The parent's activation by the pointer or its `Key` |
| `KeyPressed`, `KeyReleased`, `KeyActive`, `KeyInactive` | A key anywhere in the display |
| `MousePressed`, `MouseHovered`, ... | The pointer only; see [mouse events](mouse-events.md) |

## Activation

`Button`, `Rectangle`, `Ellipse`, `Polygon`, `Image`, `PixelStream`, and
`Container` activate when the pointer is pressed on them or when their `Key`
goes down. Activation states are conditional children of those elements:

| Element | Active when |
|---------|-------------|
| `Pressed` | Activation starts; active for one frame |
| `Released` | Activation ends; active for one frame |
| `Active` | The pointer or the key is holding the parent |
| `Inactive` | Neither is holding the parent |

| Attribute | Type | Description |
|-----------|------|-------------|
| `Key` | key constant | Optional key that activates the element, such as `#_key_enter_` |

The pointer and the key form one activation. Holding both and letting go of one
keeps the parent active, so `Pressed` and `Released` fire once per hold.

```xml
<Variable Type="#_variable_integer_" InitialValue="0">commits</Variable>

<Rectangle X="20" Y="20" Width="160" Height="44" Key="#_key_enter_">
    <Inactive><Rectangle FillColor="0.13 0.16 0.19 1"/></Inactive>
    <Active><Rectangle FillColor="0.10 0.36 0.43 1"/></Active>
    <Pressed><Set Variable="commits" Operator="#_set_add_">1</Set></Pressed>
    <Text X="80" Y="22" LocalAlignX="#_align_center_" LocalAlignY="#_align_middle_">COMMIT</Text>
</Rectangle>
```

On a [button](buttons.md), activation drives the button type: a toggle with
`Key="#_key_p_"` flips on a click or on P. A key only starts an activation if it
goes down while the button accepts input, so a key already held when a button
becomes enabled does nothing until it is pressed again.

A `Key` belongs to the element, so it only works while that element is drawn.
The same key can act differently on two panels, and a key inside a false `If`
branch does nothing.

## Key events

Key events check a key regardless of any parent. Use them for display-wide
hotkeys. They can appear anywhere `Set` can.

| Element | Active when |
|---------|-------------|
| `KeyActive` | The key is held down |
| `KeyInactive` | The key is up |
| `KeyPressed` | The key goes down; active for one frame |
| `KeyReleased` | The key is released; active for one frame |

`Key` is required:

```xml
<KeyActive Key="#_key_right_arrow_">
    <Set Variable="offset" Operator="#_set_add_">2</Set>
</KeyActive>
```

Nest key events to require a modifier. The inner event only runs while the
outer key is held:

```xml
<KeyActive Key="#_key_left_ctrl_">
    <KeyPressed Key="#_key_s_">
        <Set Variable="saves" Operator="#_set_add_">1</Set>
    </KeyPressed>
</KeyActive>
```

Left and right modifiers are separate keys.

## Keys

Keys are physical keys, not typed characters: `#_key_a_` matches the A key with
or without Shift. See [key constants](constants.md#key-constants) for the full
list.

Key edges are measured between rendered frames. A key that goes down and back
up within one frame produces no event.

`samples/keyboard` shows key events, a keyed button, and a keyed rectangle.

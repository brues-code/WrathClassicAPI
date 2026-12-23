# FontStrings

## Font string metrics

These methods measure a font string's text, and limit how many lines it can
wrap to.

| Method | Description |
|---|---|
| `FontString:GetUnboundedStringWidth()` | Returns the width of the whole text on one line, as if nothing limited the width. Returns `0` when there is no text or no font. |
| `FontString:GetLineHeight()` | Returns the height of one line of text. The line spacing (`GetSpacing`) is not included. Returns `0` when there is no font. |
| `FontString:GetNumLines()` | Returns the number of lines the whole text wraps to at the font string's current width. `SetMaxLines` does not change it. Returns `0` when there is no text or no font. |
| `FontString:GetWrappedWidth()` | Returns the width of the widest line of the text as it wraps at the font string's current width. Returns `0` when there is no text or no font. |
| `FontString:IsTruncated()` | Returns `true` when the text does not fit and is shown shortened, ending in `...`. |
| `FontString:SetTextToFit([text])` | Sets the text, as `SetText` does, and removes the font string's own width, so that it is as wide as the text on one line. With no `text`, the text is cleared. |
| `FontString:SetMaxLines(maxLines)` | Sets the most lines the text can wrap to. Text past the last line is shortened to end in `...`. `0` removes the limit. `maxLines` is required. |
| `FontString:GetMaxLines()` | Returns the line limit, or `0` when there is none. |

The width, height and truncation are for the size the text is drawn at, after
any pending layout change. You can call them right after `SetText`,
`SetWidth` or `SetPoint`.

```lua
-- A one-line label that shows the whole name in a tooltip when it is cut off.
label:SetWidth(120)
label:SetMaxLines(1)
label:SetText(name)
if label:IsTruncated() then
    owner.fullName = name
end

-- Show a "more" button when the description wraps past three lines.
body:SetText(description)
moreButton:SetShown(body:GetNumLines() > 3)
```

In XML, use the font string attribute `maxLines="2"`.

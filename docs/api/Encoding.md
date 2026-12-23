# Encoding

Encoding and serialization under `C_EncodingUtil`. Every string argument
and result is binary-safe: embedded NUL bytes are kept, except where a
function below says its source ends at the first NUL.

A `source` must be a string or a number. Anything else, or a missing
argument, raises the call's usage error, for example
`bad argument #1 to '?' (Usage: local output = C_EncodingUtil.EncodeHex(source))`.
An enum argument must be `nil` or a number in the enum's range.

`Constants.EncodingLimits` holds the limits below:
`EncodingDecompressSizeLimit` (`104857600`, 100 MiB) and
`EncodingStackSizeLimit` (`100`).

## `C_EncodingUtil.EncodeHex` / `DecodeHex`

`EncodeHex(source)` returns two lowercase hex digits per byte.
`DecodeHex(source)` is the inverse and reads either case.

```lua
C_EncodingUtil.EncodeHex("Hi")     -- "4869"
C_EncodingUtil.DecodeHex("4869")   -- "Hi"
```

`DecodeHex` reads its source up to the first NUL byte. An odd number of
characters raises an error. The result is always half as long as the
source: from the first character that isn't a hex digit, the bytes are
zero.

## `C_EncodingUtil.EncodeBase64` / `DecodeBase64`

`EncodeBase64(source [, variant])` and `DecodeBase64(source [, variant])`.
`variant` is an `Enum.Base64Variant`:

- `Enum.Base64Variant.Standard` (`0`, the default): the `+` and `/` alphabet.
- `Enum.Base64Variant.StandardUrlSafe` (`1`): the `-` and `_` alphabet.

Encoding always pads with `=`. Decoding never fails: it reads both
alphabets whatever the variant, skips any other character, and stops at
the first `=`. Characters at the end that don't make a full group of four
and have no `=` after them are dropped.

```lua
C_EncodingUtil.EncodeBase64("Man")                                              -- "TWFu"
C_EncodingUtil.EncodeBase64("\255\255\254", Enum.Base64Variant.StandardUrlSafe) -- "___-"
C_EncodingUtil.DecodeBase64("TWFu")                                             -- "Man"
```

## `C_EncodingUtil.CompressString` / `DecompressString`

`CompressString(source [, method [, level]])` and
`DecompressString(source [, method])`. `method` is an
`Enum.CompressionMethod`, the same for both calls:

- `Enum.CompressionMethod.Deflate` (`0`, the default): raw deflate, no header or checksum.
- `Enum.CompressionMethod.Zlib` (`1`): a zlib header.
- `Enum.CompressionMethod.Gzip` (`2`): a gzip header.

`level` is an `Enum.CompressionLevel`: `Default` (`0`, the default),
`OptimizeForSpeed` (`1`) or `OptimizeForSize` (`2`).

`DecompressString` does not detect the format: pass the method the data
was compressed with. Corrupt or truncated data raises
`DecompressString(): internal decompression error`, and output past 100 MiB
raises a size-limit error.

```lua
local packed = C_EncodingUtil.CompressString(text, Enum.CompressionMethod.Zlib)
C_EncodingUtil.DecompressString(packed, Enum.CompressionMethod.Zlib) == text   -- true
```

## `C_EncodingUtil.SerializeJSON` / `DeserializeJSON`

`SerializeJSON(value [, options])` returns `value` as JSON text.

- `nil` is `null`. Whole numbers are written as integers.
- A table whose keys are exactly `1` to `n` is an array (an empty table
  is `[]`). Any other table is an object, and must have only string keys.
- Object keys come in the order `next` gives them.

These raise an error: infinity or NaN, a key that isn't a string, a table
that contains itself, tables nested more than 100 deep, and a function,
userdata or thread. With `options = { ignoreSerializationErrors = true }`,
such a value is written as `null` and such a key is skipped.

`DeserializeJSON(source)` returns the value. `null` becomes `nil` (a hole
in an array, a missing field in an object), and the last of two equal
keys wins. The source ends at its first NUL byte. A source that doesn't
start with a JSON value raises an error. An error after an array or
object has started ends it and returns what was read: `"[1,2,x"` gives
`{1, 2}`.

```lua
C_EncodingUtil.SerializeJSON({ 1, 2, 3 })          -- "[1,2,3]"
C_EncodingUtil.SerializeJSON({ name = "Bob" })     -- {"name":"Bob"}
local t = C_EncodingUtil.DeserializeJSON('{"x":10,"y":[true,null]}')
-- t.x == 10, t.y[1] == true, t.y[2] == nil
```

## `C_EncodingUtil.SerializeCBOR` / `DeserializeCBOR`

`SerializeCBOR(value [, options])` returns `value` as CBOR bytes.

- Strings are byte strings. Whole numbers are integers; other numbers use
  the shortest float that holds them exactly.
- A table whose keys are all whole numbers from `1` up, with the largest
  key at most twice the number of keys, is an array as long as the largest
  key, with `null` in the holes. Any other table is a map, with keys of
  any type in the order `next` gives them.

A table that contains itself, tables nested more than 100 deep, and a
function, userdata or thread raise an error. With
`options = { ignoreSerializationErrors = true }`, such a value is written
as `undefined`.

`DeserializeCBOR(source)` returns one value for each item in the source,
at most 100. `null` and `undefined` become `nil`; text and byte strings
become strings. Tags, indefinite lengths and incomplete data raise an
error.

```lua
local blob = C_EncodingUtil.SerializeCBOR({ id = 7, tags = { "a", "b" } })
local t = C_EncodingUtil.DeserializeCBOR(blob)
-- t.id == 7, t.tags[1] == "a"
```

# Templates of vanillapdf.fuzz.encryption_dictionary

Each template is an empty document with a title. Vanilla.PDF encrypted it with the owner password `owner` and the user password `user`, one template per revision of the standard security handler:

| Template | Algorithm | Revision |
|----------|-----------|----------|
| `rc4_40.pdf` | RC4 40-bit | 2 |
| `rc4_128.pdf` | RC4 128-bit | 3 |
| `aes_128.pdf` | AES 128-bit | 4 |
| `aes_256.pdf` | AES 256-bit | 6 |

The encryption dictionary was then copied into the trailer, in place of the reference `/Encrypt 5 0 R`. Each of its values is a placeholder that holds the original value, for example `/R {4}`. The fuzz target replaces a placeholder with data from the input, or writes the original value without the braces.

Nothing after the trailer is addressed by an offset, so a replacement of any length keeps the cross-reference table valid. The original encryption dictionary, object 5, stays in the body. It is not used, because the trailer no longer refers to it.

Placeholders are only searched in the trailer: the body contains encrypted binary data. The templates are binary files for git (`*.pdf binary` in `.gitattributes`), so line endings are never converted.

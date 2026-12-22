# The design system's files

Copies of the files Kestrel builds from, out of the Kestrel design system, a Claude artifact
(<https://claude.ai/artifact/LZ4dkwwPmpJgWd5eFENJxu>). The design system is the source; a file here
changes only by copying a new version in, as a commit of its own.

| File | From | Version |
| --- | --- | --- |
| `tokens.json` | `project/tokens.json` | The same bytes in the design system's version 1797926863-37a8 and in V1 at revision `60d688b3` |

`task tokens` writes `src/ui/tokens.hpp` from `tokens.json`; that header is committed. A test fails
when the two disagree.

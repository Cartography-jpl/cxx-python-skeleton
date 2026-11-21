# `Exception::operator<<` and gcc's `-fsanitize=vptr` (2026-11-13)

Found in geocal on 2026-11-13; written here so the skeleton does the same. **Done in the skeleton
2026-11-21** (`lib/skeleton_exception.h`, test `skeleton_exception/long_chain`).

## The problem

`lib/skeleton_exception.h` (line 134 on 2026-11-13) has `operator<<` as a member template:

    template<class T> Exception& operator<<(const T& V)

geocal's `geocal_exception.h` was copied from it. With gcc 15's `-fsanitize=vptr` (part of
`-fsanitize=undefined`, so `--enable-sanitizers`), a chain `e << a << b << c ...` takes compile time that
doubles with each `<<`. `vptr` checks the object of every member function call on a polymorphic class; in
a chain that object is the whole chain to its left. It is a gcc bug, not a problem in the code.

geocal's numbers (gcc 15.2, `-Og -g`, blitz headers in scope), for one chain in a member function:

| `<<` in the chain | compile time with `vptr` |
|---|---|
| 17 | 8 s |
| 20 | 25 s |
| 23 | more than 4 minutes |
| 22 (the real files) | more than 11 hours, never finished |

With only the exception header included, 26 `<<` still compiled in 3 s, so how bad it gets depends on what
else is in scope. Every other UBSan check, and ASan, compiled the same files in seconds. `std::ostream`
chains are not affected. The skeleton's own chains are short, so its sanitizer build hasn't hit this; the
point is that projects started from the skeleton, and framework (F1 step 6 copies `skeleton_exception.h`),
start with the safe form.

## The fix (what geocal did)

Rename the member to `append` and add a free function that calls it, with a comment saying why:

    template<class T> Exception& append(const T& V) { ... the old operator<< body ... }
    ...
    template<class T> inline Exception& operator<<(Exception& E, const T& V)
    {
      return E.append(V);
    }

`e << x` is unchanged for callers. Derived exception classes still work (a derived lvalue binds to
`Exception&`). The one thing it drops is `<<` on a temporary (`Exception() << x`). With the free function,
geocal's 23-`<<` test chain compiles in 4 s and the two real files in 5 s each, with `vptr` on.

geocal: `lib/GeoCalCore/Support/geocal_exception.h` (the comment above the free `operator<<`) and the test
`geocal_exception/long_chain` (a 22-`<<` chain, `append`, and `<<` on a derived class). Details in geocal's
`claude_notes/modernization_progress_log.md`, entry "2026-11-13: ... `Exception` `operator<<` made a free
function".

## When

The maintainer's decision (2026-11-13): the change is small, so make it in the skeleton too, rather than
wait for a hang. Add it to the "Notes for geocal" style list as a geocal → skeleton change (geocal has it
first this time).

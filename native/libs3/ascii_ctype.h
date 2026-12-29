// Included before every source of libs3. It decides with isalnum() which characters of an object's name are written as %XX - byte by
// byte. In a UTF-8 locale of macOS (Qt sets the user's) half of the bytes above 127 are "letters": the names of the request were then
// not encoded as the server expects, and every object with a name that is not ASCII was refused.
#include <cctype>
#undef isalnum
#undef isalpha
#undef isdigit
#undef tolower
static inline int ascii_isdigit(int c) { return c >= '0' && c <= '9'; }
static inline int ascii_isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static inline int ascii_isalnum(int c) { return ascii_isdigit(c) || ascii_isalpha(c); }
static inline int ascii_tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c; }
#define isalnum ascii_isalnum
#define isalpha ascii_isalpha
#define isdigit ascii_isdigit
#define tolower ascii_tolower

/*
 Shared functions between Controller & Overseer
*/

// Numeric validation from https://rosettacode.org/wiki/Determine_if_a_string_is_numeric#C
int is_num (const char * s)
{
    if (s == NULL || *s == '\0' || isspace(*s))
      return 0;
    char * p;
    strtod (s, &p);
    return *p == '\0';
}

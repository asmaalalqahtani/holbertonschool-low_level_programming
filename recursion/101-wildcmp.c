#include "main.h"

/**
 * wildcmp - compares two strings, the second can contain wildcards
 * @s1: the first string
 * @s2: the second string, where a star replaces any string
 *
 * Return: 1 if the strings can be considered identical, 0 otherwise
 */
int wildcmp(char *s1, char *s2)
{
	if (*s2 == '*')
	{
		if (*(s2 + 1) == '*')
			return (wildcmp(s1, s2 + 1));
		if (wildcmp(s1, s2 + 1))
			return (1);
		if (*s1 == '\0')
			return (0);
		return (wildcmp(s1 + 1, s2));
	}
	if (*s1 != *s2)
		return (0);
	if (*s1 == '\0')
		return (1);
	return (wildcmp(s1 + 1, s2 + 1));
}

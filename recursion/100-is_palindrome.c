#include "main.h"

/**
 * get_length - returns the length of a string
 * @s: the string to measure
 *
 * Return: the length of the string
 */
int get_length(char *s)
{
	if (*s == '\0')
		return (0);
	return (1 + get_length(s + 1));
}

/**
 * check_palindrome - compares characters from both ends of a string
 * @s: the string
 * @start: the index on the left side
 * @end: the index on the right side
 *
 * Return: 1 if all the pairs match, 0 otherwise
 */
int check_palindrome(char *s, int start, int end)
{
	if (start >= end)
		return (1);
	if (s[start] != s[end])
		return (0);
	return (check_palindrome(s, start + 1, end - 1));
}

/**
 * is_palindrome - checks if a string is a palindrome
 * @s: the string
 *
 * Return: 1 if s is a palindrome, 0 otherwise
 */
int is_palindrome(char *s)
{
	return (check_palindrome(s, 0, get_length(s) - 1));
}

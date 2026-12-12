#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int f1(int n)
{
	return ((n ^ 0x3b) & 0x3f);
}

int f2(const char *s, int len)
{
	int acc = 0, i;

	for (i = 0; i < len; i++)
		acc += (char)s[i];
	return ((acc ^ 0x4f) & 0x3f);
}

int f3(const char *s, int len)
{
	int acc = 1, i;

	for (i = 0; i < len; i++)
		acc *= (char)s[i];
	return ((acc ^ 0x55) & 0x3f);
}

int f4(const char *s, int len)
{
	int m = (char)s[0], i, r;

	for (i = 0; i < len; i++)
		if ((char)s[i] > m)
			m = (char)s[i];
	srand(m ^ 0xe);
	r = rand();
	return (r & 0x3f);
}

int f5(const char *s, int len)
{
	int acc = 0, i, c;

	for (i = 0; i < len; i++)
	{
		c = (char)s[i];
		acc += c * c;
	}
	return ((acc ^ 0xef) & 0x3f);
}

int f6(int c)
{
	int i, r = 0;

	for (i = 0; i < c; i++)
		r = rand();
	return ((r ^ 0xe5) & 0x3f);
}

int main(int argc, char **argv)
{
	const char *table =
		"A-CHRDw87lNS0E9B2TibgpnMVys5XzvtOGJcYLU+4mjW6fxqZeF3Qa1rPhdKIouk";
	const char *u;
	int len;
	char key[7];

	if (argc < 2)
		return (1);
	u = argv[1];
	len = (int)strlen(u);

	key[0] = table[f1(len)];
	key[1] = table[f2(u, len)];
	key[2] = table[f3(u, len)];
	key[3] = table[f4(u, len)];
	key[4] = table[f5(u, len)];
	key[5] = table[f6((char)u[0])];
	key[6] = '\0';

	printf("%s\n", key);
	return (0);
}

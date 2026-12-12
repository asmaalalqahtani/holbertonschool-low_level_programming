#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * main - generates a valid key for crackme5 from a username
 * @argc: argument count
 * @argv: argument vector; argv[1] is the username
 *
 * Return: 0 on success, 1 if no username is given
 */
int main(int argc, char **argv)
{
	char table[65];
	const char *u;
	int len, i, sum = 0, prod = 1, mx, sq = 0, r = 0;
	char key[7];

	if (argc < 2)
		return (1);
	strcpy(table, "A-CHRDw87lNS0E9B2TibgpnMVys5Xzvt");
	strcat(table, "OGJcYLU+4mjW6fxqZeF3Qa1rPhdKIouk");
	u = argv[1];
	len = (int)strlen(u);
	mx = (char)u[0];
	for (i = 0; i < len; i++)
	{
		sum += (char)u[i];
		prod *= (char)u[i];
		sq += (char)u[i] * (char)u[i];
		if ((char)u[i] > mx)
			mx = (char)u[i];
	}
	key[0] = table[(len ^ 0x3b) & 0x3f];
	key[1] = table[(sum ^ 0x4f) & 0x3f];
	key[2] = table[(prod ^ 0x55) & 0x3f];
	srand(mx ^ 0xe);
	key[3] = table[rand() & 0x3f];
	key[4] = table[(sq ^ 0xef) & 0x3f];
	for (i = 0; i < (char)u[0]; i++)
		r = rand();
	key[5] = table[(r ^ 0xe5) & 0x3f];
	key[6] = '\0';
	printf("%s\n", key);
	return (0);
}

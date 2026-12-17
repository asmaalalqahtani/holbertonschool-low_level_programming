#include <elf.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define HEADER_SIZE 64
#define HEADER_SIZE_32 52

/**
 * print_error - prints an error message and exits with code 98
 * @message: the message
 * @name: the name of the file
 */
void print_error(char *message, char *name)
{
	dprintf(STDERR_FILENO, "Error: %s: %s\n", message, name);
	exit(98);
}

/**
 * get_number - reads a number from the header, in the right byte order
 * @h: the header
 * @start: the index of the first byte
 * @size: the number of bytes
 *
 * Return: the number
 */
unsigned long int get_number(unsigned char *h, int start, int size)
{
	unsigned long int n = 0;
	int i;

	for (i = 0; i < size; i++)
	{
		if (h[5] == 2)
			n = (n << 8) | h[start + i];
		else
			n = (n << 8) | h[start + size - 1 - i];
	}
	return (n);
}

/**
 * print_ident - prints the magic, the class, the data and the version
 * @h: the header
 */
void print_ident(unsigned char *h)
{
	int i;

	printf("ELF Header:\n  Magic:  ");
	for (i = 0; i < 16; i++)
		printf(" %02x", h[i]);
	printf("\n  %-35s", "Class:");
	if (h[4] == 0)
		printf("none\n");
	else if (h[4] == 1)
		printf("ELF32\n");
	else if (h[4] == 2)
		printf("ELF64\n");
	else
		printf("<unknown: %x>\n", h[4]);
	printf("  %-35s", "Data:");
	if (h[5] == 0)
		printf("none\n");
	else if (h[5] == 1)
		printf("2's complement, little endian\n");
	else if (h[5] == 2)
		printf("2's complement, big endian\n");
	else
		printf("<unknown: %x>\n", h[5]);
	printf("  %-35s%d", "Version:", h[6]);
	if (h[6] == EV_CURRENT)
		printf(" (current)");
	printf("\n");
}

/**
 * print_osabi - prints the OS/ABI and the ABI version
 * @h: the header
 */
void print_osabi(unsigned char *h)
{
	char *names[] = {
		"UNIX - System V", "UNIX - HP-UX", "UNIX - NetBSD",
		"UNIX - GNU", NULL, NULL, "UNIX - Solaris", "UNIX - AIX",
		"UNIX - IRIX", "UNIX - FreeBSD", "UNIX - TRU64",
		"Novell - Modesto", "UNIX - OpenBSD", "VMS - OpenVMS",
		"HP - Non-Stop Kernel", "AROS"
	};

	printf("  %-35s", "OS/ABI:");
	if (h[7] < 16 && names[h[7]] != NULL)
		printf("%s\n", names[h[7]]);
	else if (h[7] == 97 && get_number(h, 18, 2) == 40)
		printf("ARM\n");
	else
		printf("<unknown: %x>\n", h[7]);
	printf("  %-35s%d\n", "ABI Version:", h[8]);
}

/**
 * print_type - prints the type of the file
 * @h: the header
 */
void print_type(unsigned char *h)
{
	unsigned int type = get_number(h, 16, 2);
	char *names[] = {
		"NONE (None)", "REL (Relocatable file)",
		"EXEC (Executable file)", "DYN (Shared object file)",
		"CORE (Core file)"
	};

	printf("  %-35s", "Type:");
	if (type < 5)
		printf("%s\n", names[type]);
	else if (type >= 0xff00)
		printf("Processor Specific: (%x)\n", type);
	else if (type >= 0xfe00)
		printf("OS Specific: (%x)\n", type);
	else
		printf("<unknown>: %x\n", type);
}

/**
 * main - displays the information contained in the header of an ELF file
 * @ac: the number of arguments
 * @av: the arguments
 *
 * Return: 0 on success
 */
int main(int ac, char **av)
{
	unsigned char h[HEADER_SIZE] = {0};
	ssize_t r;
	int fd;

	if (ac != 2)
	{
		dprintf(STDERR_FILENO, "Usage: elf_header elf_filename\n");
		exit(98);
	}
	fd = open(av[1], O_RDONLY);
	if (fd == -1)
		print_error("Can't open file", av[1]);
	r = read(fd, h, HEADER_SIZE);
	if (close(fd) == -1)
		print_error("Can't close file", av[1]);
	if (r == -1)
		print_error("Can't read file", av[1]);
	if (r < 4 || h[0] != 0x7f || h[1] != 'E' || h[2] != 'L' || h[3] != 'F')
		print_error("Not an ELF file", av[1]);
	if (r < HEADER_SIZE_32 || (h[4] == 2 && r < HEADER_SIZE))
		print_error("Incomplete ELF header", av[1]);
	print_ident(h);
	print_osabi(h);
	print_type(h);
	printf("  %-35s0x%lx\n", "Entry point address:",
		get_number(h, 24, h[4] == 2 ? 8 : 4));
	return (0);
}

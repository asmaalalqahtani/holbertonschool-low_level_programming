# C - Doubly linked lists

This project implements a doubly linked list of integers in C and a set
of functions to manipulate it.

## Environment
* Ubuntu 20.04 LTS
* Compiled with: gcc -Wall -Werror -Wextra -pedantic -std=gnu89
* Betty style compliant

## Data structure
typedef struct dlistint_s
{
	int n;
	struct dlistint_s *prev;
	struct dlistint_s *next;
} dlistint_t;

## Files
* 0-print_dlistint.c - Prints all elements, returns node count
* 1-dlistint_len.c - Returns number of elements
* 2-add_dnodeint.c - Adds a node at the beginning
* 3-add_dnodeint_end.c - Adds a node at the end
* 4-free_dlistint.c - Frees the list
* 5-get_dnodeint.c - Returns the nth node
* 6-sum_dlistint.c - Returns the sum of all data
* 7-insert_dnodeint.c - Inserts a node at a given index
* 8-delete_dnodeint.c - Deletes the node at a given index
* 102-result - Largest palindrome from two 3-digit numbers

## Author
Asma

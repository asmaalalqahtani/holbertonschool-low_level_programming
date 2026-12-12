#include <stdlib.h>
#include "lists.h"

/**
 * add_dnodeint_end - Adds a node at the end of a dlistint_t list.
 * @head: Address of the head pointer.
 * @n: Value to store in the new node.
 *
 * Return: Address of the new node, or NULL on failure.
 */
dlistint_t *add_dnodeint_end(dlistint_t **head, const int n)
{
	dlistint_t *new_node;
	dlistint_t *current;

	if (head == NULL)
		return (NULL);

	new_node = malloc(sizeof(dlistint_t));
	if (new_node == NULL)
		return (NULL);

	new_node->n = n;
	new_node->next = NULL;
	new_node->prev = NULL;

	if (*head == NULL)
	{
		*head = new_node;
		return (new_node);
	}

	current = *head;
	while (current->next != NULL)
		current = current->next;

	current->next = new_node;
	new_node->prev = current;
	return (new_node);
}

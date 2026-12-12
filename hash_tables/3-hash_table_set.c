#include "hash_tables.h"

/**
 * create_node - creates a new hash node
 * @key: the key, duplicated into the node
 * @value: the value, already duplicated
 *
 * Return: pointer to the new node, or NULL on failure
 */
hash_node_t *create_node(const char *key, char *value)
{
	hash_node_t *node;

	node = malloc(sizeof(hash_node_t));
	if (node == NULL)
		return (NULL);

	node->key = strdup(key);
	if (node->key == NULL)
	{
		free(node);
		return (NULL);
	}
	node->value = value;
	node->next = NULL;
	return (node);
}

/**
 * hash_table_set - adds an element to the hash table
 * @ht: the hash table to add or update the key/value to
 * @key: the key, cannot be an empty string
 * @value: the value associated with the key, it is duplicated
 *
 * Return: 1 if it succeeded, 0 otherwise
 */
int hash_table_set(hash_table_t *ht, const char *key, const char *value)
{
	unsigned long int index;
	hash_node_t *node;
	char *new_value;

	if (ht == NULL || key == NULL || *key == '\0' || value == NULL)
		return (0);

	new_value = strdup(value);
	if (new_value == NULL)
		return (0);

	index = key_index((const unsigned char *)key, ht->size);

	for (node = ht->array[index]; node != NULL; node = node->next)
	{
		if (strcmp(node->key, key) == 0)
		{
			free(node->value);
			node->value = new_value;
			return (1);
		}
	}

	node = create_node(key, new_value);
	if (node == NULL)
	{
		free(new_value);
		return (0);
	}
	node->next = ht->array[index];
	ht->array[index] = node;

	return (1);
}

#include <stdio.h>
#include <stdlib.h>

/**
 * is_number - checks if a string contains only digits
 * @s: the string to check
 *
 * Return: 1 if only digits, 0 otherwise
 */
int is_number(char *s)
{
	int j;

	if (s[0] == '\0')
		return (0);
	for (j = 0; s[j] != '\0'; j++)
	{
		if (s[j] < '0' || s[j] > '9')
			return (0);
	}
	return (1);
}

/**
 * main - adds positive numbers given as arguments
 * @argc: number of command line arguments
 * @argv: array of the command line arguments
 *
 * Return: 0 on success, 1 if an argument is not a number
 */
int main(int argc, char *argv[])
{
	int i;
	int sum;

	sum = 0;
	for (i = 1; i < argc; i++)
	{
		if (!is_number(argv[i]))
		{
			printf("Error\n");
			return (1);
		}
		sum += atoi(argv[i]);
	}
	printf("%d\n", sum);
	return (0);
}


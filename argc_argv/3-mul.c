#include <stdio.h>
#include <stdlib.h>

/**
 * main - multiplies two numbers given as arguments
 * @argc: number of command line arguments
 * @argv: array of the command line arguments
 *
 * Return: 0 on success, 1 if there are not exactly two numbers
 */
int main(int argc, char *argv[])
{
	if (argc != 3)
	{
		printf("Error\n");
		return (1);
	}
	printf("%d\n", atoi(argv[1]) * atoi(argv[2]));
	return (0);
}

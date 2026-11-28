#include <stdio.h>

/**
 * main - prints the number of arguments passed to the program
 * @argc: number of command line arguments
 * @argv: array of the command line arguments
 *
 * Return: Always 0
 */
int main(int argc, char *argv[])
{
	(void)argv;
	printf("%d\n", argc - 1);
	return (0);
}


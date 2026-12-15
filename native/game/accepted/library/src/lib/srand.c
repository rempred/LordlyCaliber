extern volatile unsigned int g_rand_state;

void srand(unsigned int seed)
{
    g_rand_state = seed;
}

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

int main(int argc, char* argv[])
{
    if(argc != 3)
    {
        printf("Usage: %s<initial_value><poly>\n", argv[0]);
        return 1;
    }
    uint16_t poly = (uint16_t)atoi(argv[2]);
    uint16_t initial_val = (uint16_t)atoi(argv[1]);
    char input_buff[20] = {0};
    while(1)
    {
        puts("please enter a hex_value to calculate:(q to quit)");
        scanf("%19s", input_buff);
        if(input_buff[0] == 'q' || input_buff[0] == 'Q')break;
        uint16_t value = (uint16_t)strtol(input_buff, NULL, 16);
        initial_val ^= value;
        for(uint8_t i=0;i<16;i++)
        {
            if(initial_val & 0x8000)
            {
                initial_val <<= 1;
                initial_val ^= poly;
            }else
            {
                initial_val <<= 1;
            }
        }
    }
    printf("result=%#.4x\n", initial_val);
    return 0;
}
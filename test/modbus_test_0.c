#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>


unsigned long long get_tick_ms(void);
void error_handling(char* str);
int main(int argc, char* argv[])
{
    if(argc != 3)
    {
        printf("Usage: %s <IP><port>\n", argv[0]);
        exit(1);
    }

    int len = 0;
    uint8_t Message_tx[128];
    uint8_t Message_rx[128];

    int clnt_sock = socket(AF_INET, SOCK_STREAM, 0);
    if(clnt_sock == -1)error_handling("Socket Error!");

    struct sockaddr_in Serv_Add;
    memset(&Serv_Add, 0, sizeof(Serv_Add));
    Serv_Add.sin_family = AF_INET;
    Serv_Add.sin_addr.s_addr = inet_addr(argv[1]);
    Serv_Add.sin_port = htons(atoi(argv[2]));

    if(connect(clnt_sock, (struct sockaddr*)&Serv_Add, sizeof(Serv_Add)) == -1)
    error_handling("Connect Error!");

    while(1)
    {
        printf("enter: how much data would you like to send?\n");
        printf("0 to quit\n");
        scanf("%d", &len);
        if(len == 0)break;
        printf("please enter %d data(hex)\n", len);
        for(uint16_t i=0;i<len;i++)
        {
            scanf("%x", (int*)&Message_tx[i]);
        }
        for(uint16_t i=0;i<len;printf("%.2x ", Message_tx[i++]));
        printf("\n");


        int send_len = write(clnt_sock, Message_tx, len);
        if(send_len == -1)error_handling("Send Error!");

        uint8_t recv_count = 0;
        unsigned long long Tick = get_tick_ms();
        while(recv_count<6)
        {
            recv_count += read(clnt_sock, &Message_rx[recv_count], 6);
            //if((get_tick_ms() - Tick)>5000)error_handling("Timeout!");
        }
        recv_count = 0;
        uint16_t PDU_Len = (Message_rx[4]<<8) | Message_rx[5];
        Tick = get_tick_ms();
        while(recv_count<PDU_Len)
        {
            recv_count += read(clnt_sock, &Message_rx[6+recv_count], PDU_Len);
            //if((get_tick_ms() - Tick)>5000)error_handling("Timeout!");
        }
        printf("Recv Data:");
        for(uint16_t i=0;i<(PDU_Len + 6);printf("%.2x ", Message_rx[i++]));
        printf("\n");
    }
    if(close(clnt_sock) == -1)error_handling("Close Error!");
    return 0;
}

void error_handling(char* str)
{
    printf("%s\n", str);
    exit(1);
}

unsigned long long get_tick_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (unsigned long long)((tv.tv_sec)*1000 + (tv.tv_usec)/1000);
}
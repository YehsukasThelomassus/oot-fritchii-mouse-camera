#define ZM_TEST
#include "ZeldaMouse.c"
/* 1: same travel, different speeds -> same stick turn. 2: Fritchii-style client receives valid packets. */
int main(void) {
    int bad = 0; double base = 0;
    for (int v = 100; v <= 800; v *= 2) { double t = 0, moved = 0; debt_x = debt_y = 0;
        for (int i = 0; i < 40000; i++) { double dx = moved < 400 ? v * 0.0005 : 0; moved += dx; aim(dx, 0, 0.0005); double s = ((stick & 255) - 127) / 127.0; if (s > .12) t += (s - .12) / .88 * 0.0005; }
        if (!base) base = t; printf("aim: 400 px at %d px/s -> %.3f s of full stick\n", v, t); if (!(base > 0.05) || !(fabs(t / base - 1) < .1)) bad++, puts("aim turn depends on speed"); if (stick != (127 | 127 << 8)) bad++, puts("stick not centred"); }
    aim(0, -300, .0005); if ((stick >> 8) <= 127) bad++, puts("mouse up must be stick up"); InterlockedExchange(&stick, 200 | 90 << 8);
    CreateThread(NULL, 0, pad_server, NULL, 0, NULL); Sleep(400);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(26760); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    unsigned char q[28] = "DSUC", b[200]; *(unsigned *)(q + 16) = 0x100002; sendto(s, (char *)q, 28, 0, (void *)&a, sizeof a);
    DWORD to = 1500, ln = 0; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, 4);
    for (int i = 0; i < 5; i++) { int k = recv(s, (char *)b, 200, 0); if (k != 100) { bad++; printf("packet %d\n", k); break; } unsigned c = *(unsigned *)(b + 8); *(unsigned *)(b + 8) = 0;
        if (c != crc32(b, 100) || b[42] != 200 || b[43] != 90 || b[20] != 0 || *(unsigned *)(b + 32) <= ln) bad++, puts("bad packet"); ln = *(unsigned *)(b + 32); }
    if (crc32((unsigned char *)"123456789", 9) != 0xCBF43926u) bad++, puts("crc");
    printf(bad ? "FAILED %d\n" : "HELPER TESTS PASS\n", bad); return bad;
}

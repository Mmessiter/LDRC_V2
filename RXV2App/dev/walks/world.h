// The board, the flight controller and the transmitter, for walk_test (world.cpp)
#ifdef __cplusplus
extern "C" {
#endif
void world_init(int dongle, int word_ms, int bank);                 // the bank switch and the flight controller stand on this bank
void world_to(unsigned ms);                                         // time goes on
int  world_msp(int fn, const unsigned char* d, int n, int walk, const char* home, unsigned char* out, int* outLen, unsigned* end);   // a phone's /api/msp -> the HTTP code; end = when its answer is ready
void world_event(unsigned at, char kind, int v);                    // o/f: transmitter on/off, s/r: its bank switch / rates switch to v, S: the bank switch to v just behind the board's next look (MSP 101) - between that and what follows it, D: the same, and back at once, d: the flight controller gives no answer (1) or does again (0), a: armed (1) or not, A: armed just behind the board's next look, l: it does the next request of function v, but its answer is lost on the wire
long world_age(void);                                               // state.json rf.last_pkt_ms
unsigned world_packets(void);                                       // state.json rf.packets
int  world_live_steps(void);                                          // how often a walk has chosen a bank other than its home while its receiver heard the transmitter
int  world_bank(int rates); int world_switch(int rates); int world_saves(void); int world_boot(int rates);   // boot: the bank it would start on
int  world_block(int kind, int bank, int flash, unsigned char* out); // kind: 0 PIDs, 1 advanced PIDs, 2 governor profile, 3 rescue, 4 rates -> its length
void world_spoil(int kind, int bank, int v);                        // somebody has changed it since the backup (in the memory and in the flash)
const char* world_log(void);                                        // what happened since the last call, line by line
#ifdef __cplusplus
}
#endif

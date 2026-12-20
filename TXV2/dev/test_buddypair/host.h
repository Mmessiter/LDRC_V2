#pragma once
#include <cstdint>
#include <cstdarg>
// what a transmitter of the pair asks of the world (test_buddypair.py): the clock, the radio, the models file, the trace
struct Host { virtual uint32_t now() = 0; virtual void tick(int me) = 0; virtual void trace(int me, const char *l) = 0;
    virtual void rate(int, int) = 0; virtual void wpipe(int, uint64_t) = 0; virtual void rpipe(int, uint64_t) = 0; virtual void listen(int, bool) = 0; virtual void channel(int, uint8_t) = 0; virtual void flushTx(int) = 0; virtual void flushRx(int) = 0;
    virtual bool available(int) = 0; virtual uint8_t size(int) = 0; virtual void read(int, uint8_t *, uint8_t) = 0; virtual bool write(int, const uint8_t *, uint8_t) = 0; virtual void ackLoad(int, const uint8_t *, uint8_t) = 0;
    virtual void model(int, uint32_t, uint64_t &id, bool &elrs) = 0; virtual const char *modelName(int, uint32_t) = 0; virtual void saved(int, uint32_t) = 0; virtual void pin10(int, bool) = 0; };
struct Tx { void (*init)(Host *, int); void (*loop)(); int64_t (*get)(const char *); void (*set)(const char *, int64_t); void (*call)(const char *, int64_t); };

#include "wobble.h"
#include "c4_handler.h"
#include "firmware_timing.h"



/* front-end register E2 monitor selection 2 with the level offset, which puts the band-passed wobble carrier on the DB input */
#define WOBBLE_MONITOR_SELECTION 0xe212
/* free-running conversion of the D8 and DB inputs */
#define WOBBLE_SAMPLER_MODE 0x81
#define WOBBLE_SAMPLER_READY 0x08
#define WOBBLE_MIDSCALE 127
/* eight reads span one carrier period at 1x and several at 4x */
#define WOBBLE_READS 8
#define WOBBLE_READS_SHIFT 3
/* frame periods outside 1.1..22 ms come from a stalled loop or a missed event and keep the previous slot width */
#define WOBBLE_PERIOD_MINIMUM 2000
#define WOBBLE_PERIOD_MAXIMUM 40000
/* nominal frame periods in Timer0 counts until the first one is measured */
#define WOBBLE_PERIOD_4X 6030


static volatile u8 far *wobble_record(void) reentrant
{
    return (volatile u8 far *)(SPIRALDRIVE_WOBBLE_RING + SPIRALDRIVE_CONTROLLER_BUFFER_CPU_OFFSET) + ((u16)firmware_raw_pipeline_target & firmware_raw_ring_mask) * SPIRALDRIVE_WOBBLE_SLOTS;
}


/* Timer0 counts since its reload, above one tick while an overflow waits for the stock tick handler */
static u16 read_timer0(void) reentrant
{
    u8 high;
    u8 low;

    do
    {
        high = firmware_timer0_high;
        low = firmware_timer0_low;
    } while(high != firmware_timer0_high);
    return (((u16)high << 8) | low) - FIRMWARE_TIMER0_RELOAD;
}


void start_wobble_capture(void) reentrant
{
    if(spiraldrive_stream_wobble == 0)
        return;

    call_write_controller_parameter(WOBBLE_MONITOR_SELECTION);
    firmware_sampler_control = 0;
    firmware_sampler_control = WOBBLE_SAMPLER_MODE;

    firmware_interrupts_enabled = 0;
    spiraldrive_wobble_tick = firmware_timer_ticks;
    spiraldrive_wobble_time = read_timer0();
    spiraldrive_wobble_elapsed = 0;
    spiraldrive_wobble_slot_width = WOBBLE_PERIOD_4X * 4 / firmware_operating_code / SPIRALDRIVE_WOBBLE_SLOTS;
    spiraldrive_wobble_event_pending = 0;
    spiraldrive_wobble_next_slot = 0;
    spiraldrive_wobble_level = 0;
    firmware_interrupts_enabled = 1;
}


void sample_wobble(void) reentrant
{
    volatile u8 far *record;
    u16 level = 0;
    u16 now;
    u16 delta;
    u16 since_event;
    u16 period;
    u16 slot;
    u8 tick;
    u8 sample;
    u8 i;

    if(spiraldrive_stream_wobble == 0)
        return;

    /* the envelope is the mean distance of the carrier samples from mid-scale */
    for(i = 0; i < WOBBLE_READS; ++i)
    {
        /* bound the wait so a stopped sampler cannot stall the acquisition loop */
        for(sample = 0xff; (firmware_sampler_ready & WOBBLE_SAMPLER_READY) == 0 && sample != 0; --sample)
            ;
        sample = firmware_sampled_input_db;
        level += sample < WOBBLE_MIDSCALE ? WOBBLE_MIDSCALE - sample : sample - WOBBLE_MIDSCALE;
    }

    /* the frame event shares this state, and a masked tick still reads consistently because the overflowed timer keeps counting */
    firmware_interrupts_enabled = 0;
    tick = firmware_timer_ticks;
    now = read_timer0();
    delta = (u16)(u8)(tick - spiraldrive_wobble_tick) * FIRMWARE_TIMER0_TICK_COUNTS + now - spiraldrive_wobble_time;
    spiraldrive_wobble_tick = tick;
    spiraldrive_wobble_time = now;
    if(spiraldrive_wobble_event_pending != 0)
    {
        /* the event stamp has no tick number, the frame interrupt can preempt the tick handler before it counts, so place it inside the time since the last pass */
        since_event = now - spiraldrive_wobble_event_time;
        if(now < spiraldrive_wobble_event_time)
            since_event += FIRMWARE_TIMER0_TICK_COUNTS;
        /* whole ticks only, a loop that adds them wraps the 16-bit sum and never ends with interrupts masked once the pass took 35 ms */
        if(delta > since_event)
            since_event += (delta - since_event) / FIRMWARE_TIMER0_TICK_COUNTS * FIRMWARE_TIMER0_TICK_COUNTS;
        period = spiraldrive_wobble_elapsed + delta - since_event;
        if(period >= WOBBLE_PERIOD_MINIMUM && period <= WOBBLE_PERIOD_MAXIMUM)
            spiraldrive_wobble_slot_width = period / SPIRALDRIVE_WOBBLE_SLOTS;
        spiraldrive_wobble_elapsed = since_event;
        spiraldrive_wobble_event_pending = 0;
    }
    else
        spiraldrive_wobble_elapsed += delta;

    spiraldrive_wobble_level = (u8)(level >> WOBBLE_READS_SHIFT);
    /* a frame that outlasts the predicted period keeps its newest sample in the last slot */
    slot = spiraldrive_wobble_elapsed / spiraldrive_wobble_slot_width;
    if(slot >= SPIRALDRIVE_WOBBLE_SLOTS)
        slot = SPIRALDRIVE_WOBBLE_SLOTS - 1;
    if(spiraldrive_wobble_next_slot > (u8)slot)
        spiraldrive_wobble_next_slot = (u8)slot;
    record = wobble_record();
    for(i = spiraldrive_wobble_next_slot; i <= (u8)slot; ++i)
        record[i] = spiraldrive_wobble_level;
    spiraldrive_wobble_next_slot = (u8)slot + 1;
    firmware_interrupts_enabled = 1;
}


void close_wobble_frame(void) reentrant
{
    volatile u8 far *record;
    u8 i;

    if(spiraldrive_stream_wobble == 0)
        return;

    /* slots the loop did not reach hold the last level */
    record = wobble_record();
    for(i = spiraldrive_wobble_next_slot; i < SPIRALDRIVE_WOBBLE_SLOTS; ++i)
        record[i] = spiraldrive_wobble_level;
    spiraldrive_wobble_next_slot = 0;
    spiraldrive_wobble_event_time = read_timer0();
    spiraldrive_wobble_event_pending = 1;
}


void stop_wobble_capture(void) reentrant
{
    if(spiraldrive_stream_wobble == 0)
        return;

    firmware_sampler_control = 0;
    call_restore_controller_monitor();
    /* frames queued while the loop is not sampling carry zeros */
    spiraldrive_wobble_next_slot = 0;
    spiraldrive_wobble_level = 0;
}

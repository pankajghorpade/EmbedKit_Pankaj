
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* UART protocol configuration */
#define SOF             0xAAU
#define MAX_PAYLOAD     16U
#define DEFAULT_TIMEOUT 50U

typedef enum
{
    WAIT_FOR_SOF,
    RECEIVE_CMD,
    RECEIVE_LEN,
    RECEIVE_PAYLOAD,
    RECEIVE_CHECKSUM
} ParserState;

typedef struct
{
    ParserState state;
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[MAX_PAYLOAD];
    uint8_t payload_index;
    uint8_t checksum;
    uint32_t last_byte_time;
    uint32_t timeout_ms;
} UARTParser;

/* Initialize parser */
static void parser_init(UARTParser *parser, uint32_t timeout_ms)
{
    memset(parser, 0, sizeof(*parser));
    parser->state = WAIT_FOR_SOF;
    parser->timeout_ms = timeout_ms;
}

/* Reset parser state */
static void parser_reset(UARTParser *parser)
{
    parser->state = WAIT_FOR_SOF;
    parser->cmd = 0U;
    parser->len = 0U;
    parser->payload_index = 0U;
    parser->checksum = 0U;
}

/* Process one received byte */
static int parser_feed(UARTParser *parser,
                       uint8_t byte,
                       uint32_t timestamp)
{
    /* Check timeout before processing the current byte */
    if ((parser->state != WAIT_FOR_SOF) &&
        (parser->timeout_ms != 0U) &&
        ((uint32_t)(timestamp - parser->last_byte_time) >
         parser->timeout_ms))
    {
        parser_reset(parser);
        return -2;
    }

    switch (parser->state)
    {
        case WAIT_FOR_SOF:
            if (byte == SOF)
            {
                parser->state = RECEIVE_CMD;
                parser->last_byte_time = timestamp;
            }
            return 0;

        case RECEIVE_CMD:
            parser->cmd = byte;
            parser->checksum = byte;
            parser->state = RECEIVE_LEN;
            break;

        case RECEIVE_LEN:
            if (byte > MAX_PAYLOAD)
            {
                parser_reset(parser);
                return -1;
            }

            parser->len = byte;
            parser->checksum ^= byte;
            parser->payload_index = 0U;

            if (parser->len == 0U)
            {
                parser->state = RECEIVE_CHECKSUM;
            }
            else
            {
                parser->state = RECEIVE_PAYLOAD;
            }
            break;

        case RECEIVE_PAYLOAD:
            parser->payload[parser->payload_index] = byte;
            parser->checksum ^= byte;
            parser->payload_index++;

            if (parser->payload_index >= parser->len)
            {
                parser->state = RECEIVE_CHECKSUM;
            }
            break;

        case RECEIVE_CHECKSUM:
            if (byte == parser->checksum)
            {
                parser->last_byte_time = timestamp;
                parser->state = WAIT_FOR_SOF;
                return 1;
            }

            parser_reset(parser);
            return -1;

        default:
            parser_reset(parser);
            return -1;
    }

    parser->last_byte_time = timestamp;
    return 0;
}

/* Feed bytes with their arrival timestamps */
static void feed_bytes(UARTParser *parser,
                       const uint8_t bytes[],
                       const uint32_t timestamps[],
                       uint32_t count)
{
    uint32_t i;

    for (i = 0U; i < count; i++)
    {
        int result;
        uint32_t gap = 0U;

        if (parser->state != WAIT_FOR_SOF)
        {
            gap = timestamps[i] - parser->last_byte_time;
        }

        result = parser_feed(parser, bytes[i], timestamps[i]);

        if (result == -2)
        {
            printf("t=%3ums   byte=0x%02X   -> "
                   "TIMEOUT (%ums gap > %ums) -- parser reset\n",
                   (unsigned int)timestamps[i],
                   (unsigned int)bytes[i],
                   (unsigned int)gap,
                   (unsigned int)parser->timeout_ms);

            /* Re-feed the same byte after timeout reset */
            result = parser_feed(parser, bytes[i], timestamps[i]);

            printf("t=%3ums   byte=0x%02X   -> receiving... "
                   "(re-fed after reset)\n",
                   (unsigned int)timestamps[i],
                   (unsigned int)bytes[i]);
        }
        else if (result == 1)
        {
            uint32_t j;

            printf("t=%3ums   byte=0x%02X   -> FRAME OK "
                   "CMD=0x%02X LEN=%u PAYLOAD=[",
                   (unsigned int)timestamps[i],
                   (unsigned int)bytes[i],
                   (unsigned int)parser->cmd,
                   (unsigned int)parser->len);

            for (j = 0U; j < parser->len; j++)
            {
                printf("%02X", (unsigned int)parser->payload[j]);

                if (j < (uint32_t)(parser->len - 1U))
                {
                    printf(" ");
                }
            }

            printf("]\n");
        }
        else if (result == -1)
        {
            printf("t=%3ums   byte=0x%02X   -> "
                   "CHECKSUM / INVALID LEN ERROR -- parser reset\n",
                   (unsigned int)timestamps[i],
                   (unsigned int)bytes[i]);
        }
        else
        {
            printf("t=%3ums   byte=0x%02X   -> receiving...\n",
                   (unsigned int)timestamps[i],
                   (unsigned int)bytes[i]);
        }
    }
}

/* Run assignment test cases */
int main(void)
{
    UARTParser parser;

    /* Test 1: Clean valid frame */
    const uint8_t test1_bytes[] =
        {0xAA, 0x01, 0x03, 0x10, 0x20, 0x30, 0x02};

    const uint32_t test1_times[] =
        {0, 5, 10, 15, 20, 25, 30};

    /* Test 2 and Test 4: Timeout and recovery */
    const uint8_t test2_bytes[] =
        {0xAA, 0x01, 0x03, 0x10,
         0xAA, 0x05, 0x01, 0x7F, 0x7B};

    const uint32_t test2_times[] =
        {0, 5, 10, 15, 200, 200, 205, 210, 220};

    /* Test 3: Two valid frames back-to-back */
    const uint8_t test3_bytes[] =
        {0xAA, 0x03, 0x01, 0x55, 0x57,
         0xAA, 0x04, 0x02, 0xAA, 0xBB, 0x17};

    const uint32_t test3_times[] =
        {0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50};

    printf("\n========== TEST 1: CLEAN VALID FRAME ==========\n");

    parser_init(&parser, DEFAULT_TIMEOUT);
    feed_bytes(&parser, test1_bytes, test1_times,
               (uint32_t)(sizeof(test1_bytes) /
                          sizeof(test1_bytes[0])));

    printf("\n========== TEST 2: TIMEOUT AND RECOVERY ==========\n");

    parser_init(&parser, DEFAULT_TIMEOUT);
    feed_bytes(&parser, test2_bytes, test2_times,
               (uint32_t)(sizeof(test2_bytes) /
                          sizeof(test2_bytes[0])));

    printf("\n========== TEST 3: TWO VALID FRAMES ==========\n");

    parser_init(&parser, DEFAULT_TIMEOUT);
    feed_bytes(&parser, test3_bytes, test3_times,
               (uint32_t)(sizeof(test3_bytes) /
                          sizeof(test3_bytes[0])));

    printf("\n========== TEST 4: TIMEOUT DISABLED ==========\n");
    printf("Timeout = 0 ms (disabled)\n");

    parser_init(&parser, 0U);
    feed_bytes(&parser, test2_bytes, test2_times,
               (uint32_t)(sizeof(test2_bytes) /
                          sizeof(test2_bytes[0])));

    printf("\nAll test cases completed.\n");

    return 0;
}

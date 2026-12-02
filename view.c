
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "view.h"

#define HEADER_SIZE 10

/* Decode ID3 synchsafe tag size. */
static uint32_t decode_tag_size(const unsigned char *header)
{
    return ((uint32_t)(header[6] & 0x7F) << 21) |
           ((uint32_t)(header[7] & 0x7F) << 14) |
           ((uint32_t)(header[8] & 0x7F) << 7) |
           (uint32_t)(header[9] & 0x7F);
}

/* Decode ID3v2.3 frame size (big endian). */
static uint32_t decode_frame_size(const unsigned char *header)
{
    return ((uint32_t)header[4] << 24) |
           ((uint32_t)header[5] << 16) |
           ((uint32_t)header[6] << 8) |
           (uint32_t)header[7];
}

/*
 * Display text according to ID3 text encoding.
 *
 * Encoding 0: ISO-8859-1
 * Encoding 1: UTF-16 with BOM
 * Encoding 2: UTF-16BE
 * Encoding 3: UTF-8
 *
 * Basic UTF-16 support: ASCII characters are displayed directly.
 */
static void display_text(const unsigned char *data, uint32_t size)
{
    if (data == NULL || size < 1)
        return;

    unsigned char encoding = data[0];

    if (encoding == 0 || encoding == 3)
    {
        for (uint32_t i = 1; i < size; i++)
        {
            if (data[i] == 0)
                break;

            putchar(data[i]);
        }
    }
    else if (encoding == 1 || encoding == 2)
    {
        uint32_t i = 1;
        int little_endian = 0;

        /* Detect UTF-16 BOM for encoding 1. */
        if (encoding == 1 && size >= 3)
        {
            if (data[1] == 0xFF && data[2] == 0xFE)
            {
                little_endian = 1;
                i = 3;
            }
            else if (data[1] == 0xFE && data[2] == 0xFF)
            {
                little_endian = 0;
                i = 3;
            }
        }

        while (i + 1 < size)
        {
            uint16_t character;

            if (little_endian)
            {
                character = data[i] |
                            ((uint16_t)data[i + 1] << 8);
            }
            else
            {
                character = ((uint16_t)data[i] << 8) |
                            data[i + 1];
            }

            i += 2;

            if (character == 0)
                break;

            if (character < 128)
                putchar((char)character);
            else
                printf("?");
        }
    }
    else
    {
        printf("Unsupported text encoding");
    }
}

/* Display metadata frame. */
static void display_frame(const unsigned char *frame_header,
                          const unsigned char *frame_data,
                          uint32_t frame_size)
{
    printf("\nFrame ID: %.4s\n", frame_header);
    printf("Frame Size: %u bytes\n", frame_size);

    if (memcmp(frame_header, "TIT2", 4) == 0)
    {
        printf("Song Title: ");
        display_text(frame_data, frame_size);
        printf("\n");
    }
    else if (memcmp(frame_header, "TPE1", 4) == 0)
    {
        printf("Artist: ");
        display_text(frame_data, frame_size);
        printf("\n");
    }
    else if (memcmp(frame_header, "TALB", 4) == 0)
    {
        printf("Album: ");
        display_text(frame_data, frame_size);
        printf("\n");
    }
    else if (memcmp(frame_header, "TYER", 4) == 0)
    {
        printf("Year: ");
        display_text(frame_data, frame_size);
        printf("\n");
    }
    else if (memcmp(frame_header, "TCON", 4) == 0)
    {
        printf("Genre: ");
        display_text(frame_data, frame_size);
        printf("\n");
    }
    else if (memcmp(frame_header, "COMM", 4) == 0)
    {
        printf("Comment: ");

        /*
         * COMM structure:
         * 1 byte encoding
         * 3 bytes language
         * Description
         * Comment text
         *
         * Our editor writes an empty description.
         */
        if (frame_size >= 5)
        {
            unsigned char encoding = frame_data[0];

            /*
             * Construct a normal text field:
             * encoding byte + comment text.
             *
             * display_text() expects the encoding
             * byte at position zero.
             */
            uint32_t text_size = frame_size - 4;

            unsigned char *text = malloc(text_size);

            if (text != NULL)
            {
                text[0] = encoding;

                memcpy(text + 1,
                       frame_data + 5,
                       frame_size - 5);

                display_text(text, text_size);

                free(text);
            }
            else
            {
                printf("Memory allocation failed");
            }
        }

        printf("\n");
    }
    else if (memcmp(frame_header, "APIC", 4) == 0)
    {
        printf("Album artwork frame found.\n");
    }
}

/* Main MP3 metadata viewing function. */
int view_mp3(const char *filename)
{
    FILE *fptr = NULL;

    unsigned char header[HEADER_SIZE];
    unsigned char frame_header[10];

    unsigned char *frame_data = NULL;

    uint32_t tag_size;
    uint32_t total_read = 0;

    int result = -1;

    if (filename == NULL)
    {
        printf("Invalid filename\n");
        return -1;
    }

    fptr = fopen(filename, "rb");

    if (fptr == NULL)
    {
        perror("Unable to open MP3 file");
        return -1;
    }

    printf("MP3 file opened successfully!\n");

    /* Read ID3 header. */
    if (fread(header, 1, HEADER_SIZE, fptr) != HEADER_SIZE)
    {
        printf("Unable to read ID3 header\n");
        goto cleanup;
    }

    if (memcmp(header, "ID3", 3) != 0)
    {
        printf("ID3 tag not found!\n");
        goto cleanup;
    }

    printf("ID3 tag found!\n");
    printf("ID3 Major Version: %u\n", header[3]);

    /* Support ID3v2.3.0 only. */
    if (header[3] != 3 || header[4] != 0)
    {
        printf("Only ID3v2.3.0 is supported\n");
        goto cleanup;
    }

    if (header[5] != 0)
    {
        printf("Unsupported ID3 header flags\n");
        goto cleanup;
    }

    /* Validate synchsafe size bytes. */
    for (int i = 6; i < 10; i++)
    {
        if (header[i] & 0x80)
        {
            printf("Invalid ID3 tag size\n");
            goto cleanup;
        }
    }

    tag_size = decode_tag_size(header);

    printf("ID3 Tag Size: %u bytes\n", tag_size);

    /* Read metadata frames. */
    while (total_read < tag_size)
    {
        uint32_t remaining = tag_size - total_read;

        if (remaining < 10)
        {
            printf("Invalid remaining frame header size\n");
            goto cleanup;
        }

        if (fread(frame_header, 1, 10, fptr) != 10)
        {
            printf("Unable to read frame header\n");
            goto cleanup;
        }

        total_read += 10;

        /* Padding starts with zero bytes. */
        if (frame_header[0] == 0)
        {
            printf("Padding found. Stopping frame reading.\n");
            break;
        }

        uint32_t frame_size = decode_frame_size(frame_header);

        if (frame_size > tag_size - total_read)
        {
            printf("Invalid frame size. Stopping.\n");
            goto cleanup;
        }

        frame_data = malloc(frame_size > 0 ? frame_size : 1);

        if (frame_data == NULL)
        {
            printf("Memory allocation failed\n");
            goto cleanup;
        }

        if (fread(frame_data, 1, frame_size, fptr) != frame_size)
        {
            printf("Unable to read frame data\n");
            goto cleanup;
        }

        display_frame(frame_header, frame_data, frame_size);

        free(frame_data);
        frame_data = NULL;

        total_read += frame_size;
    }

    printf("\nMP3 frame reading completed.\n");

    result = 0;

cleanup:

    free(frame_data);

    if (fptr != NULL)
        fclose(fptr);

    return result;
}

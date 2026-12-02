
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "edit.h"

#define HEADER_SIZE 10
#define MAX_TAG_SIZE 268435455U

/* Return the ID3 frame corresponding to the selected edit type. */
static const char *get_frame_id(EditType type)
{
    switch (type)
    {
        case e_title:   return "TIT2";
        case e_artist:  return "TPE1";
        case e_album:   return "TALB";
        case e_year:    return "TYER";
        case e_genre:   return "TCON";
        case e_comment: return "COMM";
        default:        return NULL;
    }
}

/* Decode the four-byte synchsafe ID3 tag size. */
static uint32_t decode_tag_size(const unsigned char *header)
{
    return ((uint32_t)(header[6] & 0x7F) << 21) |
           ((uint32_t)(header[7] & 0x7F) << 14) |
           ((uint32_t)(header[8] & 0x7F) << 7) |
           (uint32_t)(header[9] & 0x7F);
}

/* Encode the ID3 tag size in synchsafe format. */
static void encode_tag_size(unsigned char *header, uint32_t size)
{
    header[6] = (size >> 21) & 0x7F;
    header[7] = (size >> 14) & 0x7F;
    header[8] = (size >> 7) & 0x7F;
    header[9] = size & 0x7F;
}

/* Decode the four-byte big-endian ID3 frame size. */
static uint32_t decode_frame_size(const unsigned char *header)
{
    return ((uint32_t)header[4] << 24) |
           ((uint32_t)header[5] << 16) |
           ((uint32_t)header[6] << 8) |
           (uint32_t)header[7];
}

/* Encode the four-byte big-endian ID3 frame size. */
static void encode_frame_size(unsigned char *header, uint32_t size)
{
    header[4] = (size >> 24) & 0xFF;
    header[5] = (size >> 16) & 0xFF;
    header[6] = (size >> 8) & 0xFF;
    header[7] = size & 0xFF;
}

/* Copy an exact number of bytes from source to destination. */
static int copy_bytes(FILE *src, FILE *dst, uint32_t count)
{
    unsigned char buffer[4096];

    while (count > 0)
    {
        size_t chunk = count < sizeof(buffer)
                     ? count : sizeof(buffer);

        if (fread(buffer, 1, chunk, src) != chunk)
            return -1;

        if (fwrite(buffer, 1, chunk, dst) != chunk)
            return -1;

        count -= (uint32_t)chunk;
    }

    return 0;
}

/* Copy the remaining MP3 audio data. */
static int copy_remaining(FILE *src, FILE *dst)
{
    unsigned char buffer[4096];
    size_t bytes;

    while ((bytes = fread(buffer, 1, sizeof(buffer), src)) > 0)
    {
        if (fwrite(buffer, 1, bytes, dst) != bytes)
            return -1;
    }

    return ferror(src) ? -1 : 0;
}

/*
 * Write a replacement text frame.
 *
 * Text frames:
 *   Encoding byte + text
 *
 * Comment frame:
 *   Encoding byte + language + description terminator + text
 */
static int write_replacement(FILE *dst,
                             const char *frame_id,
                             const char *value)
{
    unsigned char frame_header[10] = {0};
    unsigned char encoding = 0;

    size_t length = strlen(value);
    uint32_t frame_size;

    if (strcmp(frame_id, "COMM") == 0)
    {
        if (length > UINT32_MAX - 5)
            return -1;

        frame_size = (uint32_t)length + 5;
    }
    else
    {
        if (length > UINT32_MAX - 1)
            return -1;

        frame_size = (uint32_t)length + 1;
    }

    memcpy(frame_header, frame_id, 4);
    encode_frame_size(frame_header, frame_size);

    if (fwrite(frame_header, 1, 10, dst) != 10)
        return -1;

    if (fwrite(&encoding, 1, 1, dst) != 1)
        return -1;

    if (strcmp(frame_id, "COMM") == 0)
    {
        /* Language: English */
        if (fwrite("eng", 1, 3, dst) != 3)
            return -1;

        /* Empty description */
        unsigned char terminator = 0;

        if (fwrite(&terminator, 1, 1, dst) != 1)
            return -1;
    }

    if (fwrite(value, 1, length, dst) != length)
        return -1;

    return 0;
}

/* Main metadata editing function. */
int edit_mp3(Mp3Info *mp3)
{
    FILE *src = NULL;
    FILE *dst = NULL;

    unsigned char header[HEADER_SIZE];
    unsigned char frame_header[10];

    uint32_t old_tag_size;
    uint32_t total_read = 0;
    uint32_t new_tag_size;

    const char *target;
    char *temp_name = NULL;

    int temp_fd = -1;
    int found = 0;
    int result = -1;

    struct stat file_stat;

    if (mp3 == NULL ||
        mp3->filename == NULL ||
        mp3->new_value == NULL)
    {
        printf("Invalid edit information\n");
        return -1;
    }

    target = get_frame_id(mp3->edit_type);

    if (target == NULL)
    {
        printf("Invalid metadata option\n");
        return -1;
    }

    src = fopen(mp3->filename, "rb");

    if (src == NULL)
    {
        perror("Unable to open MP3 file");
        goto cleanup;
    }

    if (fstat(fileno(src), &file_stat) != 0)
    {
        perror("Unable to read file information");
        goto cleanup;
    }

    /* Read and validate ID3 header. */
    if (fread(header, 1, HEADER_SIZE, src) != HEADER_SIZE ||
        memcmp(header, "ID3", 3) != 0)
    {
        printf("Invalid or missing ID3 header\n");
        goto cleanup;
    }

    /* This editor supports ID3v2.3.0 only. */
    if (header[3] != 3 || header[4] != 0)
    {
        printf("Only ID3v2.3.0 is supported\n");
        goto cleanup;
    }

    /* Unsupported header flags. */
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

    old_tag_size = decode_tag_size(header);

    /* Create temporary file beside the original. */
    size_t name_len = strlen(mp3->filename);

    temp_name = malloc(name_len + sizeof(".tmpXXXXXX"));

    if (temp_name == NULL)
        goto cleanup;

    snprintf(temp_name, name_len + sizeof(".tmpXXXXXX"),
             "%s.tmpXXXXXX", mp3->filename);

    temp_fd = mkstemp(temp_name);

    if (temp_fd < 0)
    {
        perror("Unable to create temporary file");
        goto cleanup;
    }

    /* Preserve original file permissions. */
    if (fchmod(temp_fd, file_stat.st_mode & 07777) != 0)
    {
        perror("Unable to preserve file permissions");
        goto cleanup;
    }

    dst = fdopen(temp_fd, "wb");

    if (dst == NULL)
    {
        perror("Unable to open temporary file stream");
        goto cleanup;
    }

    temp_fd = -1; /* fd is now owned by dst */

    /* Reserve space for the new ID3 header. */
    unsigned char empty_header[HEADER_SIZE] = {0};

    if (fwrite(empty_header, 1, HEADER_SIZE, dst) != HEADER_SIZE)
        goto cleanup;

    /*
     * Process existing metadata frames.
     * Stop when padding begins.
     */
    while (total_read < old_tag_size)
    {
        uint32_t remaining = old_tag_size - total_read;

        if (remaining < 10)
        {
            printf("Invalid frame header size\n");
            goto cleanup;
        }

        if (fread(frame_header, 1, 10, src) != 10)
        {
            printf("Unable to read frame header\n");
            goto cleanup;
        }

        total_read += 10;

        /* Padding begins when the first byte is zero. */
        if (frame_header[0] == 0)
            break;

        uint32_t frame_size = decode_frame_size(frame_header);

        if (frame_size > old_tag_size - total_read)
        {
            printf("Invalid frame size\n");
            goto cleanup;
        }

        if (memcmp(frame_header, target, 4) == 0 && !found)
        {
            /* Replace the selected metadata frame. */
            if (write_replacement(dst, target,
                                  mp3->new_value) != 0)
            {
                printf("Unable to write replacement frame\n");
                goto cleanup;
            }

            found = 1;

            /* Skip the old frame payload. */
            if (fseeko(src, (off_t)frame_size, SEEK_CUR) != 0)
                goto cleanup;
        }
        else
        {
            /* Preserve all other frames exactly. */
            if (fwrite(frame_header, 1, 10, dst) != 10)
                goto cleanup;

            if (copy_bytes(src, dst, frame_size) != 0)
            {
                printf("Unable to copy existing frame\n");
                goto cleanup;
            }
        }

        total_read += frame_size;
    }

    /*
     * If the selected frame did not exist,
     * append it to the metadata tag.
     */
    if (!found)
    {
        if (write_replacement(dst, target,
                              mp3->new_value) != 0)
        {
            printf("Unable to add new metadata frame\n");
            goto cleanup;
        }
    }

    /*
     * Calculate new tag size.
     * Destination currently contains:
     * 10-byte reserved header + metadata frames.
     */
    off_t end_position = ftello(dst);

    if (end_position < HEADER_SIZE)
        goto cleanup;

    if ((uint64_t)(end_position - HEADER_SIZE) > MAX_TAG_SIZE)
    {
        printf("New ID3 tag is too large\n");
        goto cleanup;
    }

    new_tag_size = (uint32_t)(end_position - HEADER_SIZE);

    /* Build the updated ID3 header. */
    memcpy(header, "ID3", 3);
    header[3] = 3;
    header[4] = 0;
    header[5] = 0;

    encode_tag_size(header, new_tag_size);

    /*
     * Write the header at offset zero.
     */
    if (fseeko(dst, 0, SEEK_SET) != 0)
        goto cleanup;

    if (fwrite(header, 1, HEADER_SIZE, dst) != HEADER_SIZE)
        goto cleanup;

    /*
     * CRITICAL:
     * Return destination position to the end of metadata.
     * Otherwise audio data will overwrite the metadata.
     */
    if (fseeko(dst, end_position, SEEK_SET) != 0)
        goto cleanup;

    /*
     * Position source at the original audio data.
     */
    if (fseeko(src, (off_t)HEADER_SIZE + old_tag_size,
               SEEK_SET) != 0)
    {
        goto cleanup;
    }

    /* Copy original MP3 audio data. */
    if (copy_remaining(src, dst) != 0)
    {
        printf("Unable to copy MP3 audio data\n");
        goto cleanup;
    }

    /* Flush and close destination before replacing original. */
    if (fflush(dst) != 0)
        goto cleanup;

    if (fclose(dst) != 0)
    {
        dst = NULL;
        goto cleanup;
    }

    dst = NULL;

    if (rename(temp_name, mp3->filename) != 0)
    {
        perror("Unable to replace original MP3 file");
        goto cleanup;
    }

    printf("Metadata updated successfully!\n");
    result = 0;

cleanup:

    if (src != NULL)
        fclose(src);

    if (dst != NULL)
        fclose(dst);

    if (temp_fd >= 0)
        close(temp_fd);

    if (result != 0 && temp_name != NULL)
        unlink(temp_name);

    free(temp_name);

    return result;
}

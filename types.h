
#ifndef TYPES_H
#define TYPES_H

typedef enum
{
    e_view,
    e_edit,
    e_help,
    e_unsupported
} OperationType;

typedef enum
{
    e_title,
    e_artist,
    e_album,
    e_year,
    e_genre,
    e_comment,
    e_invalid
} EditType;

typedef struct
{
    OperationType operation;
    EditType edit_type;
    char *filename;
    char *new_value;
} Mp3Info;

#endif

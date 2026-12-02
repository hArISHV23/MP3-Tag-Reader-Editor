
#include <stdio.h>
#include <string.h>

#include "view.h"
#include "edit.h"
#include "types.h"


#include <stdio.h>

void display_help(void)
{
    printf("\n");
    printf("--------------- MP3 TAG READER AND EDITOR ---------------\n");

    printf("USAGE:\n");
    printf("  ./a.out -v <filename.mp3>\n");
    printf("  ./a.out -e <option> <value> <filename.mp3>\n");

    printf("\nEDIT OPTIONS:\n");
    printf("  -t : Edit song title\n");
    printf("  -a : Edit artist name\n");
    printf("  -A : Edit album name\n");
    printf("  -y : Edit release year\n");
    printf("  -m : Edit genre\n");
    printf("  -c : Edit comment\n");

    printf("\nEXAMPLES:\n");
    printf("  ./a.out -v song.mp3\n");
    printf("  ./a.out -e -t \"My New Song\" song.mp3\n");
    printf("  ./a.out -e -a \"Harish\" song.mp3\n");
    printf("  ./a.out -e -A \"My Album\" song.mp3\n");
    printf("  ./a.out -e -y \"2026\" song.mp3\n");
    printf("  ./a.out -e -m \"Rock\" song.mp3\n");
    printf("  ./a.out -e -c \"Edited by Harish\" song.mp3\n");

    printf("---------------------------------------------------------\n\n");
}


int main(int argc, char *argv[])
{
    Mp3Info mp3;

    if (argc == 2 && strcmp(argv[1], "--help") == 0)
    {
        display_help();
        return 0;
    }

    if (argc == 3 && strcmp(argv[1], "-v") == 0)
    {
        return view_mp3(argv[2]);
    }

    if (argc == 5 && strcmp(argv[1], "-e") == 0)
    {
        mp3.operation = e_edit;
        mp3.filename = argv[4];
        mp3.new_value = argv[3];

        if (strcmp(argv[2], "-t") == 0)
            mp3.edit_type = e_title;

        else if (strcmp(argv[2], "-a") == 0)
            mp3.edit_type = e_artist;

        else if (strcmp(argv[2], "-A") == 0)
            mp3.edit_type = e_album;

        else if (strcmp(argv[2], "-y") == 0)
            mp3.edit_type = e_year;

        else if (strcmp(argv[2], "-m") == 0)
            mp3.edit_type = e_genre;

        else if (strcmp(argv[2], "-c") == 0)
            mp3.edit_type = e_comment;

        else
        {
            printf("Invalid edit option\n");
            return 1;
        }

        return edit_mp3(&mp3);
    }

    printf("ERROR: INVALID ARGUMENTS\n");
    printf("Use './a.out --help' for instructions.\n");

    return 1;
}

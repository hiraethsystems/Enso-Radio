/* edits.txt: the user's changes to stations (core/edits.c). */
#include <stdlib.h>
#include <string.h>

#include "edits.h"
#include "test.h"

static station *add(station_list *l, const char *name, const char *url)
{
    station *s = station_list_add(l);
    station_set(&s->name, name);
    station_set(&s->url, url);
    station_set(&s->notes, "MP3 128k rb:abc web:http://old.example/");
    s->sort_key = strdup(name);
    return s;
}

static void test_parse_apply(void)
{
    static const char text[] =
        "# comment\n"
        "http://a/1 | | Radio Freedom | talk | https://new.example/\n"
        "http://a/2 | Better Name\n"
        "http://a/3 | | | | | Kyiv | Ukraine | 50.45 | 30,52\n"
        "not a url | x\n"
        "http://a/4 | | | | | Nowhere | X\n"
        "http://a/2 | Best Name\n";
    edit_list e;
    station_list l;
    load_report rep;
    station *s1, *s2, *s3;
    edits_init(&e);
    report_init(&rep);
    CHECK(edits_parse(&e, text, sizeof(text) - 1, &rep) == 3);
    CHECK(rep.errors == 2); /* the bad URL, and a town without a position */
    CHECK(edits_find(&e, "http://a/2") && !strcmp(edits_find(&e, "http://a/2")->name, "Best Name"));
    CHECK(edits_find(&e, "http://a/4") == NULL);

    station_list_init(&l);
    s1 = add(&l, "Радио Свобода", "http://a/1");
    s2 = add(&l, "Old", "http://a/2");
    s3 = add(&l, "Kyiv FM", "http://a/3");
    add(&l, "Other", "http://a/9");
    (void)s1;
    (void)s2;
    (void)s3;
    CHECK(edits_apply(&e, &l, NAMES_BOTH) == 3);
    CHECK(!strcmp(l.items[0].name, "Радио Свобода \xC2\xB7 Radio Freedom"));
    CHECK(!strcmp(l.items[0].own_name, "Радио Свобода"));
    CHECK(!strcmp(l.items[0].english, "Radio Freedom"));
    CHECK(!strcmp(l.items[0].genre, "talk"));
    CHECK(!strcmp(l.items[0].notes, "MP3 128k rb:abc web:https://new.example/"));
    CHECK(strstr(l.items[0].sort_key, "radio freedom") != NULL);
    CHECK(!strcmp(l.items[1].name, "Best Name"));
    CHECK(!strcmp(l.items[2].city, "Kyiv") && l.items[2].has_coords && l.items[2].lon > 30.5);
    CHECK(!strcmp(l.items[3].name, "Other"));
    station_list_free(&l);

    /* English only: the original stays findable. */
    station_list_init(&l);
    add(&l, "Радио Свобода", "http://a/1");
    CHECK(edits_apply(&e, &l, NAMES_ENGLISH) == 1);
    CHECK(!strcmp(l.items[0].name, "Radio Freedom"));
    CHECK(strncmp(l.items[0].sort_key, "radio freedom ", 14) == 0);
    station_list_free(&l);
    station_list_init(&l);
    add(&l, "Радио Свобода", "http://a/1");
    CHECK(edits_apply(&e, &l, NAMES_ORIGINAL) == 1);
    CHECK(!strcmp(l.items[0].name, "Радио Свобода"));
    station_list_free(&l);

    edits_free(&e);
    report_free(&rep);
}

static void test_set_format(void)
{
    edit_list e, back;
    station_edit ed;
    char *text;
    size_t len;
    edits_init(&e);
    memset(&ed, 0, sizeof(ed));
    ed.url = "http://a/1";
    ed.english = "Eng | lish\n";
    CHECK(edits_set(&e, &ed) == 0);
    ed.url = "http://a/2";
    ed.english = NULL;
    ed.city = "Lhasa";
    ed.country = "Tibet";
    ed.lat = 29.65;
    ed.lon = 91.1;
    ed.has_pos = 1;
    CHECK(edits_set(&e, &ed) == 0);
    text = edits_format(&e, &len);
    CHECK(text != NULL);
    CHECK(text && strstr(text, "http://a/1 |  | Eng   lish |  | \n") != NULL);
    CHECK(text && strstr(text, "http://a/2 |  |  |  |  | Lhasa | Tibet | 29.6500 | 91.1000\n") != NULL);
    edits_init(&back);
    CHECK(text && edits_parse(&back, text, len, NULL) == 2);
    CHECK(edits_find(&back, "http://a/2") && edits_find(&back, "http://a/2")->has_pos);
    edits_free(&back);
    free(text);
    /* An empty edit removes the station's line. */
    memset(&ed, 0, sizeof(ed));
    ed.url = "http://a/1";
    CHECK(edits_set(&e, &ed) == 0);
    CHECK(edits_find(&e, "http://a/1") == NULL);
    text = edits_format(&e, &len);
    CHECK(text && !strstr(text, "http://a/1"));
    free(text);
    edits_free(&e);
}

void run_edits_tests(void)
{
    test_parse_apply();
    test_set_format();
}

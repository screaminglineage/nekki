// TODO: print error messages for all sqlite3 functions on failure
// TODO: make a function that takes the data and adds them to the expense table and call
// that from both command_add and command_import (this might require the TODO from db_prepare_and_run)
// TODO: add proper help for all the commands
// TODO: add an option to edit existing expenses (also add a flag to delete)
// TODO: remove the income table and instead make the number denote what it is (positive/negative)

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sqlite/sqlite3.h"

#include "migi.h"

typedef struct Command Command;

typedef bool (*CommandFunc)(Command *self, Str program_name, int argc, char **argv, sqlite3 *db);

struct Command {
    Str name;
    Str help;
    StrSpan aliases;
    // Str signature;
    CommandFunc func;
};


bool db_init(Str db_name, sqlite3 **db) {
    bool result = false;
    Temp t = arena_temp();

    int err;
    err = sqlite3_open(str_to_cstr(t.arena, db_name), db);
    if (err) {
        migi_log(Log_Error, "Failed to open database: '%.*s'", SArg(db_name));
        goto end;
    }

    const char *expenses_table =
        "create table if not exists expenses("
            "id integer primary key not null,"
            "price varchar not null,"
            "tag varchar not null,"
            "info varchar,"
            "timestamp datetime default current_timestamp);";

    const char *income_table =
        "create table if not exists income("
            "id integer primary key not null,"
            "year varchar not null,"
            "month integer not null,"
            "income integer not null);";

    char *error_msg;

    err = sqlite3_exec(*db, expenses_table, NULL, NULL, &error_msg);
    if (err) {
        migi_log(Log_Error, "Failed to create table 'expenses': '%s'", error_msg);
        goto end;
    }

    err = sqlite3_exec(*db, income_table, NULL, NULL, &error_msg);
    if (err) {
        migi_log(Log_Error, "Failed to create table 'income': '%s'", error_msg);
        goto end;
    }

    result = true;
end:
    arena_temp_release(t);
    return result;
}


// TODO: modify the function in the following way to make it more flexible
// db_prepare_and_run(db, sql, sql_span(sql_int(1), sql_str("sadjhsa"), ...)
bool db_prepare_and_run(sqlite3 *db, Str sql, StrSpan to_bind) {
    int err;
    sqlite3_stmt *stmt;
    const char *tail_ptr;
    err = sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, &tail_ptr);
    if (err) {
        const char *error_msg = sqlite3_errmsg(db);
        migi_log(Log_Error, "Failed to prepare query: '%.*s': %s", SArg(sql), error_msg);
        return false;
    }

    for (int i = 0; i < to_bind.length; i++) {
        // TODO: is the SQLITE_STATIC lifetime here correct?
        // TODO: is always binding text a good idea (even for integers)?
        err = sqlite3_bind_text(stmt, i + 1, to_bind.data[i].data, to_bind.data[i].length, SQLITE_STATIC);
        if (err) {
            migi_log(Log_Error, "Failed to bind parameter, %d, to statement", i + 1);
            return false;
        }
    }

    do {
        err = sqlite3_step(stmt);
    } while (err == SQLITE_ROW);

    // TODO: does this return value need to be checked again since the error
    // from sqlite3_step is being checked regardless?
    sqlite3_finalize(stmt);

    if (err != SQLITE_DONE) {
        migi_log(Log_Error, "Failed to run query: '%.*s'", SArg(sql));
        return false;
    }
    migi_log(Log_Debug, "Successfully inserted data");
    return true;
}


bool db_income_exists_for_date(sqlite3 *db, Str year, Str month, int *income) {
    bool income_exists = false;

    sqlite3_stmt *stmt;
    const char *tail_ptr;
    Str sql = S("select income from income where year = ? and month = ?;");
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, &tail_ptr)) return false;
    if (sqlite3_bind_text(stmt, 1, year.data, year.length, SQLITE_STATIC)) return false;
    if (sqlite3_bind_text(stmt, 2, month.data, month.length, SQLITE_STATIC)) return false;

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        income_exists = true;
        if (income) *income = sqlite3_column_int(stmt, 0);
    }

    if (sqlite3_finalize(stmt) != SQLITE_OK) {
        migi_log(Log_Error, "Failed to run query: '%.*s'", SArg(sql));
        return false;
    }

    return income_exists;
}


#define span_push(span, item) \
    (span)->data[(span)->length++] = (item)


// NOTE: if 'increment' is true, then it adds 'income' to the old value (0 if it doesn't exist)
// TODO: make this function take in `int` for year, month, income
// To do that the TODO above the db_prepare_and_run needs to be completed
bool db_insert_income(sqlite3 *db, Str year, Str month, Str income, bool increment) {
    int old_income = 0;
    bool income_exists = db_income_exists_for_date(db, year, month, &old_income);

    // TODO: fix the TODO above db_prepare_and_run to simplify the following section
    {
        Temp tmp = arena_temp();

        if (increment) {
            char *endptr;
            int64_t income_num = strtoll(income.data, &endptr, 10);
            if (endptr != income.data + income.length) {
                migi_log(Log_Error, "expected value of type int for command 'income' but got: '%.*s'", SArg(income));
                return false;
            }
            income_num += old_income;
            income = strf(tmp.arena, "%lld", income_num);
        }

        // TODO: fix this shit
        Str sql  = str_zero();
        Str *to_bind_buf = arena_push(tmp.arena, Str, 3);
        StrSpan to_bind = {.data=to_bind_buf};
        if (income_exists) {
            sql     = S("update income set income = ? where year = ? and month = ?;");
            span_push(&to_bind, income);
            span_push(&to_bind, year);
            span_push(&to_bind, month);
            // to_bind = str_span(income, year, month);
        } else {
            sql     = S("insert into income(year, month, income) values(?, ?, ?);");
            span_push(&to_bind, year);
            span_push(&to_bind, month);
            span_push(&to_bind, income);
            // to_bind = str_span(year, month, income);
        }
        bool result = db_prepare_and_run(db, sql, to_bind); 
        arena_temp_release(tmp);
        return result;
    }
}

typedef struct {
    int year;
    int month;
} Date;


Date get_current_date() {
#if OS_WINDOWS
    SYSTEMTIME local_time;
    GetLocalTime(&local_time);
    return (Date){
        .month = local_time.wMonth,
        .year = local_time.wYear,
    };
#else
    #error "implement function for platform"
#endif
}


bool db_check_and_insert_income(sqlite3 *db) {
    Temp tmp = arena_temp();
    Date date = get_current_date();
    // TODO: fix the todo above db_prepare_and_run to not have to do this stupid shit
    Str year = strf(tmp.arena, "%d", date.year);
    Str month = strf(tmp.arena, "%d", date.month);

    if (!db_income_exists_for_date(db, year, month, NULL)) {
        int buf_size = 16;
        char *buf = arena_push(tmp.arena, char, buf_size);

        bool done = false;
        int64_t income = 0;
        do {
            fprintf(stdout, "Enter income for %.*s-%.*s: ", SArg(year), SArg(month));
            fgets(buf, buf_size, stdin);
            buf[strcspn(buf, "\n")] = 0;

            char *endptr;
            income = strtoll(buf, &endptr, 10);
            if (*endptr != '\0') {
                log_error("input was not a valid integer\n");
            } else {
                done = true;
            }
        } while (!done);

        Str income_str = strf(tmp.arena, "%lld", income);
        if (!db_insert_income(db, year, month, income_str, false)) {
            log_error("failed to insert income");
            arena_temp_release(tmp);
            return false;
        }
    }
    return true;
}


int64_t i64_from_str(Str string) {
    char *endptr;
    int64_t i64 = strtoll(string.data, &endptr, 10);
    if (endptr != string.data + string.length) return 0;
    return i64;
}


// Takes date in the format `yyyy-mm-dd[_HH:MM:SS]` and converts to ISO 8601 format
Str date_to_iso(Arena *arena, Str date) {
    StrCut datetime_cut = str_cut(date, S("_"));

    typedef struct {
        int32_t *data;
        size_t length;
    } I32Span;

    I32Span date_parts = {
        .data = arena_push(arena, int32_t, 3)
    };
    strcut_foreach(datetime_cut.head, S("-"), date_cut) {
        if (date_parts.length == 3) return str_zero();
        int num = (int)i64_from_str(date_cut.split);
        span_push(&date_parts, num);
    }
    if (date_parts.length < 3) return str_zero();

    I32Span time_parts = {
        .data = arena_push(arena, int32_t, 3)
    };
    if (datetime_cut.found) {
        strcut_foreach(datetime_cut.tail, S(":"), time_cut) {
            if (time_parts.length == 3) return str_zero();
            int num = (int)i64_from_str(time_cut.split);
            span_push(&time_parts, num);
        }
    }


#if OS_WINDOWS
    SYSTEMTIME datetime_local = {
        .wYear  = (WORD)date_parts.data[0],
        .wMonth = (WORD)date_parts.data[1],
        .wDay   = (WORD)date_parts.data[2],

        .wHour   = (WORD)time_parts.data[0],
        .wMinute = (WORD)time_parts.data[1],
        .wSecond = (WORD)time_parts.data[2],
    };
    SYSTEMTIME datetime_utc;
    if (!TzSpecificLocalTimeToSystemTime(NULL, &datetime_local, &datetime_utc)) return str_zero();
#else
#error "implement for platform"
#endif

    return strf(arena, "%02d-%02d-%02d %02d:%02d:%02d",
                        datetime_utc.wYear, datetime_utc.wMonth, datetime_utc.wDay,
                        datetime_utc.wHour, datetime_utc.wMinute, datetime_utc.wSecond);
}


bool command_add(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    unused(program_name);
    Cli cli = {0};
    Str *date = cli_add_str(S("date"), S("add expense date (in yyyy-mm-dd[_HH:MM:SS]) [default: current]"), 
                            .aliases=str_span(S("d")), .cli=&cli);

    if (!cli_parse_args(argc, argv, .help = self->help, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length < 2) {
        log_error("atleast 2 arguments needed for command: '%.*s'", SArg(self->name));
        return false;
    }

    Str price  = strlist_pop(&cli.pos_args);
    Str tag    = strlist_pop(&cli.pos_args);

    StrBuilder args = {0};

    strlist_foreach(&cli.pos_args, node) {
        Str arg = node->string;
        sb_push(&args, arg);
        sb_push_char(&args, ' ');
    }
    if (args.length > 0) args.length -= 1;  // pop off the last space
    Str info = sb_to_str(&args, .no_reset=true);

    if (!db_check_and_insert_income(db)) return false;

    bool res = false;
    if (date->length != 0) {
        Temp tmp = arena_temp();

        Str date_iso    = date_to_iso(tmp.arena, *date);
        if (date_iso.length == 0) { arena_temp_release(tmp); return false; }

        Str sql         = S("insert into expenses(price, tag, info, timestamp) values(?, ?, ?, ?);");
        StrSpan to_bind = str_span(price, tag, info, date_iso);
        res = db_prepare_and_run(db, sql, to_bind);

        arena_temp_release(tmp);
    } else {
        Str sql         = S("insert into expenses(price, tag, info) values(?, ?, ?);");
        StrSpan to_bind = str_span(price, tag, info);
        res = db_prepare_and_run(db, sql, to_bind);
    }

    log_info("Inserted: %.*s, %.*s, '%.*s'", SArg(price), SArg(tag), SArg(info));
    return res;
}





bool command_income(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    Cli cli = {0};
    bool *inc = cli_add_bool(S("inc"), S("increment income instead of setting it"), .aliases = str_span(S("i")), .cli = &cli);
    Str *date = cli_add_str(S("date"), S("modify income for month (in yyyy-mm) [default: current]"),
                                .aliases = str_span(S("d")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = "modify income", .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length == 0) {
        log_error("atleast 1 positional argument is required for command: '%.*s'", SArg(self->name));
        return false;
    }

    Str income_str = cli.pos_args.head->string;

    Str year = str_zero();
    Str month = str_zero();
    if (date->length != 0) {
        year  = str_take(*date, str_find(*date, S("-")));
        month = str_skip(*date, str_find(*date, S("-")) + 1);
    } else {
        todof("get current year and month");
    }

    return db_insert_income(db, year, month, income_str, *inc);

    unused(program_name);
}

int list_expense(void *data, int cols, char **row, char **header) {
    unused(data);
    unused(header);
    assert(cols == 5);
    printf("[%s]\t", row[0]);
    printf("%s\t", row[1]);
    printf("%s\t", row[2]);

    // 2026-11-09 09:52:00
    if (row[3]) {
        printf("'%s'\t", row[3]);
    }

    Temp tmp = arena_temp();
    Str datetime_iso = str_from_cstr(row[4]);
    StrList elems = str_split_opt(tmp.arena, datetime_iso, S("- :"), Split_Any);
    assertf(elems.length == 6, "ISO time is fucked!");

#if OS_WINDOWS
    SYSTEMTIME datetime = {0};
    datetime.wYear   = i64_from_str(strlist_pop(&elems));
    datetime.wMonth  = i64_from_str(strlist_pop(&elems));
    datetime.wDay    = i64_from_str(strlist_pop(&elems));
    datetime.wHour   = i64_from_str(strlist_pop(&elems));
    datetime.wMinute = i64_from_str(strlist_pop(&elems));
    datetime.wSecond = i64_from_str(strlist_pop(&elems));

    SYSTEMTIME datetime_local;
    if (SystemTimeToTzSpecificLocalTime(NULL, &datetime, &datetime_local)) {
        printf("%02d-%02d-%02d %02d:%02d:%02d",
                datetime_local.wYear, datetime_local.wMonth, datetime_local.wDay,
                datetime_local.wHour, datetime_local.wMinute, datetime_local.wSecond);
    } 
#else
#error "implement function for platform"
#endif
    arena_temp_release(tmp);

    printf("\n");

    return 0;
}

bool command_info(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    Cli cli = {0};
    bool *left = cli_add_bool(S("left"), S("show unused income only"),  .aliases = str_span(S("l")), .cli = &cli);
    Str *month = cli_add_str(S("month"), S("list expenses for month (in yyyy-mm) [default: current]"),
                                .aliases = str_span(S("m")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = "get info", .ignore_first=true, .cli = &cli)) return false;

    char *err;
    // TODO: only show a specific month's data
    // int ret = sqlite3_exec(db, "select * from expenses where timestamp like '2026-11-\%' escape '\\';", list_expense, NULL, &err);
    int ret = sqlite3_exec(db, "select * from expenses;", list_expense, NULL, &err);
    assertf(ret == SQLITE_OK, "failed to run sql statement: %s", err);

    return true;

    unused(self);
    unused(program_name);
    unused(argc);
    unused(argv);
}


bool command_edit(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;

    Cli cli = {0};
    bool *delete   = cli_add_bool(S("delete"), S("delete entry instead"),  .aliases = str_span(S("del")), .cli = &cli);
    int64_t *price = cli_add_i64(S("price"), S("set price"), .aliases = str_span(S("p")), .cli = &cli);
    Str *tag       = cli_add_str(S("tag"),   S("set tag"),   .aliases = str_span(S("t")), .cli = &cli);
    Str *info      = cli_add_str(S("info"),  S("set info"),  .aliases = str_span(S("i")), .cli = &cli);
    Str *date      = cli_add_str(S("date"),  S("set date"),  .aliases = str_span(S("d")), .cli = &cli);
    StrList *all   = cli_add_list(S("all"),  S("edit all"),  .aliases = str_span(S("a")), .cli = &cli);


    if (!cli_parse_args(argc, argv, .help = "edit info", .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length != 1) {
        log_error("expected at least 1 entry to %s", *delete? "delete": "edit");
        return false;
    }

    if (*delete) {
        todof("implement deletion");
    }

    // TODO: reserve the 0 ID before so that there is no ambiguity whether the user
    // entered an ID of 0 or if the parsing failed
    int id = i64_from_str(cli.pos_args.head->string);
    // TODO: check that ID is valid
    // if (!db_entry_exists(db, id)) return false;

    // TODO: Rewrite this entire thing to be more command line friendly
    // -all 100,stuff[,extra details,2026-11-09_22:51:12]
    // -price 100
    // -tag new-tag
    // -info 'extra info'
    // -date 2022-11-02
    Temp tmp = arena_temp();

    int value_int   = 0;
    Str value_str   = str_zero();
    Str field_title = str_zero();

    size_t buf_size = 256;
    char *buf = arena_push(tmp.arena, char, buf_size);
    bool done = false;
    do {
        fprintf(stdout, "Enter field to edit [p]rice/[t]ag/[i]nfo/[d]ate/: ");
        fgets(buf, buf_size, stdin);
        char field = char_to_lower(buf[0]);

        if (!(field == 'p' || field == 't' || field == 'i' || field == 'd')) {
            log_error("Enter one of p/t/i/d");
            continue;
        }

        fprintf(stdout, "Enter new value: ");
        fgets(buf, buf_size, stdin);
        Str input = {
            .data = buf,
            .length = strcspn(buf, "\n")
        };


        switch (field) {
            case 'p': {
                field_title = S("price");
                int price = i64_from_str(input);
                if (price == 0) {
                    log_error("expected int value for field: '%.*s' but got '%s'", SArg(field_title), buf);
                    continue;
                }
                value_int = price;
            } break;

            case 't': {
                field_title = S("tag");
                value_str = input;
            } break;

            case 'i': {
                field_title = S("info");
                value_str = input;
            } break;

            case 'd': {
                field_title = S("timestamp");
                Str datetime = date_to_iso(tmp.arena, input);
                if (datetime.length == 0) {
                    log_error("invalid datetime format, must be in 'yyyy-mm-dd[_HH:MM:SS]'");
                    continue;
                }
                value_str = datetime;
            } break;

            default: migi_unreachable();
        }

        done = true;
    } while (!done);

    sqlite3_stmt *stmt;
    Str sql = strf(tmp.arena, "update expenses set %.*s = ? where id = ?;", SArg(field_title));
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) {
        goto end;
    }

    if (field_title.data[0] == 'p') {
        if (sqlite3_bind_int(stmt, 1, value_int)) goto end;
    } else {
        if (sqlite3_bind_text(stmt, 1, value_str.data, value_str.length, SQLITE_STATIC)) goto end;
    }

    if (sqlite3_bind_int(stmt, 2, id)) goto end;

    if (sqlite3_step(stmt) == SQLITE_ERROR) {
        goto end;
    }

    if (sqlite3_finalize(stmt) != SQLITE_OK) {
        migi_log(Log_Error, "Failed to run query: '%.*s'", SArg(sql));
        goto end;
    }

    result = true;
end:
    arena_temp_release(tmp);
    return result;
}


// TODO: add a 4th optional field for the expense date in the CSV file
bool command_import(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;

    Cli cli = {0};
    if (!cli_parse_args(argc, argv, .help = "import data from csv", .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length == 0) {
        log_error("at least 1 positional argument is required for command: '%.*s'", SArg(self->name));
        return false;
    }

    Temp tmp = arena_temp();
    Str to_import = str_from_file(tmp.arena, cli.pos_args.head->string);

    if (!db_check_and_insert_income(db)) goto end;

    sqlite3_stmt *stmt;
    Str sql = S("insert into expenses(price, tag, info) values(?, ?, ?);");
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;

    // TODO: print proper error messages
    bool error = false;
    int line_count = 0;
    strcut_foreach_opt(to_import, S("\r\n"), Cut_Any, line) {
        if (line.split.length == 0) continue;
        line_count++;

        StrList fields = str_split(tmp.arena, line.split, S(","));
        if (fields.length < 2) {
            error = true;
            log_error("expected at least 2 fields ('price' and 'tag') in line %d", line_count);
            continue;
        }

        Str price_field = fields.head->string;
        char *endptr;
        int64_t price = strtoll(price_field.data, &endptr, 10);
        if (endptr != price_field.data + price_field.length) {
            log_error("expected value of type int for field 'price' but got: '%.*s'", SArg(price_field));
            continue;
        }

        if (sqlite3_bind_int(stmt, 1, price)) { error = true; continue; }

        Str tag_field = fields.head->next->string;
        if (sqlite3_bind_text(stmt, 2, tag_field.data, tag_field.length, SQLITE_STATIC)) { error = true; continue; }

        if (fields.length == 3) {
            Str extra_field = fields.head->next->next->string;
            if (sqlite3_bind_text(stmt, 3, extra_field.data, extra_field.length, SQLITE_STATIC)) { error = true; continue; }
        }

        if (sqlite3_step(stmt) != SQLITE_DONE) { error = true; continue; }
        if (sqlite3_reset(stmt))               { error = true; continue; }
        if (sqlite3_clear_bindings(stmt))      { error = true; continue; }
    }

    if (sqlite3_finalize(stmt) != SQLITE_OK) goto end;

    unused(program_name);
    unused(db);

    result = !error;
end:
    arena_temp_release(tmp);
    return result;
}

bool command_export(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    Cli cli = {0};
    Str *format = cli_add_str(S("format"), S("format to export in"), .aliases = str_span(S("f")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = "export data", .ignore_first=true, .cli = &cli)) return false;

    unused(self);
    unused(program_name);
    unused(argc);
    unused(argv);
    unused(db);
    todo();
    return false;
}


bool command_stat(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    // TODO: sort expenditure by tag
    unused(self);
    unused(program_name);
    unused(argc);
    unused(argv);
    unused(db);
    todo();
    return false;
}


int main(int argc, char **argv) {
    int result = 1;

    // TODO: also init an arena and pass it into each function
    sqlite3 *db = NULL;
    if (!db_init(S("data.db"), &db)) {
        goto end;
    }

    Command commands[] = {
        {
            .name    = S("add"),
            .help    = S("add new"),
            .aliases = str_span(S("a")),
            .func    = command_add,
        },
        {
            .name    = S("income"),
            .help    = S("income related"),
            .aliases = str_span(S("i")),
            .func    = command_income,
        },
        {
            .name    = S("stat"),
            .help    = S("show stats"),
            .aliases = str_span(S("s"), S("stats")),
            .func    = command_stat,
        },
        {
            .name    = S("info"),
            .help    = S("get info"),
            .func    = command_info,
        },
        {
            .name    = S("edit"),
            .help    = S("edit info"),
            .func    = command_edit,
        },
        {
            .name    = S("import"),
            .help    = S("import data"),
            .aliases = str_span(S("imp")),
            .func    = command_import,
        },
        {
            .name    = S("export"),
            .help    = S("export data"),
            .aliases = str_span(S("e"), S("exp")),
            .func    = command_export,
        },
    };

    Str program_name = str_from_cstr(shift_args(argc, argv));
    assertf(argc != 0, "atleast 1 argument required");

    StrSpan args = {0};
    Str command = str_from_cstr(shift_args(argc, argv));

    bool found = false;
    array_foreach(commands, cmd) {
        if (str_eq(command, cmd->name) || str_eq_any_span(command, cmd->aliases)) {
            found = true;
            result = !cmd->func(cmd, program_name, argc, argv, db);
            break;
        }
    }

    if (!found) {
        log_error("No such command: '%.*s'", SArg(command));
    }
    result = result || !found;
end:
    sqlite3_close(db);
    return result;
}


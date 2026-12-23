// TODO: print error messages for all sqlite3 functions on failure
// TODO: make a function that takes the data and adds them to the expense table
// and call that from both command_add and command_import (this might require
// the TODO from db_prepare_and_run)
// TODO: init an arena and pass it into each function
// TODO: rename `price` to `amount` instead
// TODO: clean up the display of tabled data
// TODO: make funds into a sub-sub command (factor out the subcommand system
// into functions)
// TODO: add a target to each fund, and print a progress bar until its reached
// TODO: find each occurence of strlist_pop which checks if the list isnt empty
// beforehand, and remove that check since strlist_pop already checks for that
// case and returns an empty string

// TODO: add a new column that stores the fund id as a foreign key on expenses
// which are `add-fund`

// TODO: add a `fund edit` subcommand similar to the `edit` subcommand
// TODO: it might be easier to make a general editing feature that is used by
// both the edit subcommands that act on different tables
// TODO: when -delete is used on an expense that was added by fund-add, then the
// value should also be subtracted from the funds table as well. In order to do
// this, the fund id needs to be stored as a foreign key like the previous TODO

// TODO: import/export dont support funds table as well as datetime_transaction
// field
// TODO: add a flag to import that to also support time in local timezone

// TODO: add a flag to subcommand 'list' which adds up the deferred prices too
// Also add a similar flag which includes deferred prices in next month's list

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#if OS_LINUX
    #include <time.h>
#endif

#include "sqlite/sqlite3.h"

#define MIGI_INCLUDE_FILESYSTEM
#define MIGI_INCLUDE_PROCESS
#include "migi.h"

#ifndef NEKKI_GIT_COMMIT_HASH
    #define NEKKI_GIT_COMMIT_HASH unknown
#endif


// NOTE: the order and size of elements matters in this struct (TODO: does it still matter now, after creating the union??)
typedef struct {
    union {
        struct {
            int16_t year;
            int16_t month;
            int16_t day;
        };
        int16_t date[3];
    };

    union {
        struct {
            int16_t hour;
            int16_t min;
            int16_t sec; 
        };
        int16_t time[3];
    };
} DateTime;

typedef enum {
    DateTime_Local = bit(0),
    DateTime_Utc   = bit(1),
} DateTimeOpt;

DateTime datetime_now(DateTimeOpt flags) {
#if OS_WINDOWS
    SYSTEMTIME local_time;
    if (flags & DateTime_Utc) {
        GetSystemTime(&local_time);
    } else if (flags & DateTime_Local) {
        GetLocalTime(&local_time);
    } else {
        migi_unreachable();
    }

    return (DateTime){
        .year  = local_time.wYear,
        .month = local_time.wMonth,
        .day   = local_time.wDay,
        .hour  = local_time.wHour,
        .min   = local_time.wMinute,
        .sec   = local_time.wSecond,
    };
#else
    time_t now = time(NULL);

    struct tm datetime;

    // NOTE: localtime and gmtime are not thread-safe
    // use localtime_r and gmtime_r if multi-threading is required sometime (probably never)
    if (flags & DateTime_Utc) {
        datetime = *gmtime(&now);
    } else if (flags & DateTime_Local) {
        datetime = *localtime(&now);
    } else {
        migi_unreachable();
    }

    return (DateTime){
        .year  = datetime.tm_year + 1900,
        .month = datetime.tm_mon  + 1,
        .day   = datetime.tm_mday,
        .hour  = datetime.tm_hour,
        .min   = datetime.tm_min,
        .sec   = datetime.tm_sec,
    };
#endif
}

typedef enum {
    WeekDay_Sun   = 0,
    WeekDay_Mon   = 1,
    WeekDay_Tue   = 2,
    WeekDay_Wed   = 3,
    WeekDay_Thurs = 4,
    WeekDay_Fri   = 5,
    WeekDay_Sat   = 6,
} WeekDay;

// Taken and adapted from: https://iq.opengenus.org/tomohiko-sakamoto-algorithm/#gsc.tab=0
WeekDay day_of_week_for_date(DateTime datetime) {
    int days[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }; 
    if (datetime.month < 3) datetime.year--;
    return (datetime.year + datetime.year / 4 - datetime.year / 100 + datetime.year / 400 + days[datetime.month - 1] + datetime.day) % 7;
}

typedef enum {
    Month_Jan = 1,
    Month_Feb = 2,
    Month_Mar = 3,
    Month_Apr = 4,
    Month_May = 5,
    Month_Jun = 6,
    Month_Jul = 7,
    Month_Aug = 8,
    Month_Sep = 9,
    Month_Oct = 10,
    Month_Nov = 11,
    Month_Dec = 12,
} Month;


const char *month_names_short[] = {
    [Month_Jan] = "jan",
    [Month_Feb] = "feb",
    [Month_Mar] = "mar",
    [Month_Apr] = "apr",
    [Month_May] = "may",
    [Month_Jun] = "jun",
    [Month_Jul] = "jul",
    [Month_Aug] = "aug",
    [Month_Sep] = "sep",
    [Month_Oct] = "oct",
    [Month_Nov] = "nov",
    [Month_Dec] = "dec",
};


int16_t days_of_month(int year, Month month) {
    bool is_leap = ((year % 100 != 0) && (year % 4 == 0)) || (year % 400 == 0);

    switch (month) {
        case Month_Feb:
            return is_leap? 29: 28;
        break;

        case Month_Apr:
        case Month_Jun:
        case Month_Sep:
        case Month_Nov:
            return 30;
        break;

        case Month_Jan:
        case Month_Mar:
        case Month_May:
        case Month_Jul:
        case Month_Aug:
        case Month_Oct:
        case Month_Dec:
            return 31;
        break;

        default:
            migi_unreachable();
    }

}


bool date_is_valid(DateTime datetime) {
    return between(datetime.year,  1, 9999)
        && between(datetime.month, 1, 12)
        && between(datetime.day,   1, days_of_month(datetime.year, datetime.month));
}


bool time_is_valid(DateTime datetime) {
    return between(datetime.hour,  0, 23)
        && between(datetime.min,   0, 59)
        && between(datetime.sec,   0, 59);
}


bool datetime_is_valid(DateTime datetime) {
    return date_is_valid(datetime) && time_is_valid(datetime);
}


// NOTE: parses 'yyyy-mm-dd'
bool date_from_str(Str date_str, DateTime *datetime) {
    int count = 3;
    strcut_foreach_opt(date_str, S("-"), Cut_Reverse, cut) {
        if (count == 0) return false;
        int64_t num;
        if (!i64_from_str_ex(cut.split, &num)) return false;

        datetime->date[--count] = (int16_t)num;
    }

    return date_is_valid(*datetime);
}


// NOTE: parses 'hh[:mm[:ss]][am/pm]'
bool time_from_str(Str time_str, DateTime *datetime) {
    mem_clear_array(datetime->time, array_len(datetime->time));

    bool am = false;
    bool pm = false;
    if (str_ends_with(time_str, S("am")) || str_ends_with(time_str, S("AM"))) {
        am = true;
    }
    if (str_ends_with(time_str, S("pm")) || str_ends_with(time_str, S("PM"))) {
        pm = true;
    }
    if (am || pm) time_str = str_drop(time_str, 2);


    int count = 0;
    strcut_foreach(time_str, S(":"), cut) {
        if (count == 3) return false;
        int64_t num;
        if (!i64_from_str_ex(cut.split, &num)) return false;
        datetime->time[count++] = (int16_t)num;
    }

    if (am && datetime->hour == 12) {
        datetime->hour = 0;
    } else if (pm && datetime->hour < 12) {
        datetime->hour += 12;
    }

    return time_is_valid(*datetime);
}



// Validates whether date is in ISO 8601 format
// 2026-11-14 19:30:25
// TODO: check whether this function works for edge cases
bool iso_date_validate(Str date_to_validate) {
    StrCut datetime = str_cut(date_to_validate, S(" "));
    if (!datetime.found) return false;

    Str date = datetime.head;
    Str time = datetime.tail;

    int count = 0;
    strcut_foreach(date, S("-"), cut) {
        int64_t num = i64_from_str(cut.split);
        switch (count) {
            // year
            case 0: {
                if (!between(num, 0, 9999)) return false;
            } break;

            // month
            case 1: {
                if (!between(num, 1, 12)) return false;
            } break;

            // day
            case 2: {
                if (!between(num, 1, 31)) return false;
            } break;

            default:
                return false;
        }
        count++;
    }

    count = 0;
    strcut_foreach(time, S(":"), cut) {
        int64_t num = i64_from_str(cut.split);
        switch (count) {
            // hour
            case 0: {
                if (!between(num, 0, 23)) return false;
            } break;

            // minute
            case 1: {
                if (!between(num, 0, 59)) return false;
            } break;

            // second
            case 2: {
                if (!between(num, 0, 59)) return false;
            } break;

            default:
                return false;
        }

        count++;
    }

    return true;
}


DateTime get_prev_month(DateTime datetime) {
    DateTime result = datetime;

    if (result.month == Month_Jan) {
        result.year -= 1;
        result.month = Month_Dec;
    } else {
        result.month -= 1;
    }
    result.day = 1;

    return result;
}


DateTime get_next_month(DateTime datetime) {
    DateTime result = datetime;

    if (result.month == Month_Dec) {
        result.year += 1;
        result.month = Month_Jan;
    } else {
        result.month += 1;
    }
    result.day = 1;

    return result;
}


int16_t last_working_day_of_month(DateTime datetime) {
    datetime.day = days_of_month(datetime.year, datetime.month);

    // subtract days for sunday or saturday
    WeekDay day_of_week = day_of_week_for_date(datetime);
    if (day_of_week == WeekDay_Sun) {
        datetime.day -= 2;
    } else if (day_of_week == WeekDay_Sat) {
        datetime.day -= 1;
    }
    return datetime.day;
}

DateTime get_prev_day(DateTime datetime) {
    DateTime result = datetime;

    if (result.day == 1) {
        result.year  = (datetime.month == Month_Jan)? datetime.year - 1: datetime.year;
        result.month = (datetime.month == Month_Jan)? Month_Dec        : datetime.month - 1;
        result.day   = (int16_t)days_of_month(result.year, result.month);
    } else {
        result.day -= 1;
    }

    return result;
}


DateTime get_next_day(DateTime datetime) {
    DateTime result = datetime;

    int last_day = days_of_month(datetime.year, datetime.month);

    if (datetime.day == last_day) {
        result.day   = 1;
        result.month = (datetime.month == Month_Dec)? Month_Jan        : datetime.month + 1;
        result.year  = (datetime.month == Month_Dec)? datetime.year + 1: datetime.year;
    } else {
        result.day  += 1;
    }

    return result;
}

// TODO: make these functions into a single one
// datetime_convert(source, dest) where source/dest can be local or utc respectively
DateTime datetime_to_utc(DateTime local) {
#if OS_WINDOWS
    SYSTEMTIME datetime_local = (SYSTEMTIME){
        .wYear   = local.year,
        .wMonth  = local.month,
        .wDay    = local.day,
        .wHour   = local.hour,
        .wMinute = local.min,
        .wSecond = local.sec,
    };

    SYSTEMTIME datetime_utc;
    if (!TzSpecificLocalTimeToSystemTime(NULL, &datetime_local, &datetime_utc)) return (DateTime){0};

    return (DateTime){
        .year  = datetime_utc.wYear,
        .month = datetime_utc.wMonth,
        .day   = datetime_utc.wDay,
        .hour  = datetime_utc.wHour,
        .min   = datetime_utc.wMinute,
        .sec   = datetime_utc.wSecond,
    };
#else
    struct tm datetime = {
        .tm_year   = local.year  - 1900,
        .tm_mon    = local.month - 1,
        .tm_mday   = local.day,
        .tm_hour   = local.hour,
        .tm_min    = local.min,
        .tm_sec    = local.sec,
    };

    time_t time = mktime(&datetime);
    struct tm datetime_utc = *gmtime(&time);

    return (DateTime){
        .year  = datetime_utc.tm_year + 1900,
        .month = datetime_utc.tm_mon  + 1,
        .day   = datetime_utc.tm_mday,
        .hour  = datetime_utc.tm_hour,
        .min   = datetime_utc.tm_min,
        .sec   = datetime_utc.tm_sec,
    };
#endif
}


DateTime datetime_to_local(DateTime utc) {
#if OS_WINDOWS
    SYSTEMTIME datetime_utc = (SYSTEMTIME){
        .wYear   = utc.year,
        .wMonth  = utc.month,
        .wDay    = utc.day,
        .wHour   = utc.hour,
        .wMinute = utc.min,
        .wSecond = utc.sec,
    };

    SYSTEMTIME datetime_local;
    bool res = SystemTimeToTzSpecificLocalTime(NULL, &datetime_utc, &datetime_local);
    assert(res = true);

    return (DateTime){
        .year  = datetime_local.wYear,
        .month = datetime_local.wMonth,
        .day   = datetime_local.wDay,
        .hour  = datetime_local.wHour,
        .min   = datetime_local.wMinute,
        .sec   = datetime_local.wSecond,
    };
#else
   struct tm datetime = {
        .tm_year   = utc.year  - 1900,
        .tm_mon    = utc.month - 1,
        .tm_mday   = utc.day,
        .tm_hour   = utc.hour,
        .tm_min    = utc.min,
        .tm_sec    = utc.sec,
    };

    time_t time = timegm(&datetime);
    struct tm datetime_local = *localtime(&time);

    return (DateTime){
        .year  = datetime_local.tm_year + 1900,
        .month = datetime_local.tm_mon  + 1,
        .day   = datetime_local.tm_mday,
        .hour  = datetime_local.tm_hour,
        .min   = datetime_local.tm_min,
        .sec   = datetime_local.tm_sec,
    };
#endif
}


// NOTE: takes a datetime in the local time zone
Str datetime_to_iso(Arena *arena, DateTime datetime_local) {
    DateTime datetime_utc = datetime_to_utc(datetime_local);
    if (datetime_utc.year == 0) return str_zero();

    return strf(arena, "%04d-%02d-%02d %02d:%02d:%02d",
            datetime_utc.year, datetime_utc.month, datetime_utc.day,
            datetime_utc.hour, datetime_utc.min, datetime_utc.sec);
}


// NOTE: parses date in the format 'yyyy-mm-dd' or 'today' and time in the format 'hh[:mm[:ss]][am/pm]' or 'now'
// `date` and `time` may be empty strings, in which case, the values from `datetime_default` will be used
bool parse_to_iso_with_default(Arena *arena, Str date, Str time, DateTime datetime_default, Str *iso_date) {
    if (date.length != 0) {
        if (!date_from_str(date, &datetime_default)) {
            log_error("invalid date format: '%.*s', must be in '[yyyy-[mm-]]dd'", SArg(date));
            return false;
        }
    }

    if (time.length != 0) {
        if (!time_from_str(time, &datetime_default)) {
            log_error("invalid time format: '%.*s', must be in 'hh[:mm[:ss]][am/pm]'", SArg(time));
            return false;
        }
    }

    *iso_date = datetime_to_iso(arena, datetime_default);
    return iso_date->length != 0;
}


// Doesnt overwrite the values of `fallback`, so it can be used to set default values
bool parse_month(Str month, DateTime *fallback) {
    StrCut cut = str_cut(month, S("-"));

    if (cut.found) {
        fallback->year  = (int16_t)i64_from_str(cut.head);
        fallback->month = (int16_t)i64_from_str(cut.tail);
        return date_is_valid(*fallback);
    }

    // Check for month number
    int64_t num;
    if (i64_from_str_ex(month, &num) && between(num, 1, 12)) {
        fallback->month = (int16_t)num;
        return true;
    }

    // Check for month name
    for (int i = Month_Jan; i <= Month_Dec; i++) {
        if (str_eq_cstr(month, month_names_short[i], 0)) {
            fallback->month = (int16_t)i;
            return true;
        }
    }
    return false;
}


typedef struct Command Command;

typedef bool (*CommandFunc)(Command *self, Str program_name, int argc, char **argv, sqlite3 *db);

struct Command {
    Str name;
    Str help;
    StrSpan aliases;
    // Str signature;
    CommandFunc func;
};


typedef enum {
    // Expenses fields
    DBField_Id,
    DBField_Price,
    DBField_Tag,
    DBField_Info,
    DBField_Datetime_Add,
    DBField_Datetime_Tx,

    // Funds fields
    DBField_Fund_Amount_Default,

    DBField_Count
} DBField;

const char *db_field_names[] = {
    // Expenses fields
    [DBField_Id]           = "id",
    [DBField_Price]        = "price",
    [DBField_Tag]          = "tag",
    [DBField_Info]         = "info",
    [DBField_Datetime_Add] = "datetime_added",
    [DBField_Datetime_Tx]  = "datetime_transaction",


    // Funds fields
    [DBField_Fund_Amount_Default] = "amount_default",
};

static_assert(array_len(db_field_names) == DBField_Count, "the number of database fields have changed");

bool db_init(Str db_name, sqlite3 **db) {
    bool result = false;
    Temp t = arena_temp();

    if (sqlite3_open(str_to_cstr(t.arena, db_name), db)) {
        migi_log(Log_Error, "Failed to open database: '%.*s'", SArg(db_name));
        goto end;
    }

    static_assert(array_len(db_field_names) == DBField_Count, "the number of database fields have changed");
    Str expenses_table = strf(t.arena,
        "create table if not exists expenses(  \
        %s integer primary key not null,       \
        %s integer not null,                   \
        %s varchar not null,                   \
        %s varchar,                            \
        %s datetime default current_timestamp, \
        %s datetime default current_timestamp);",
        db_field_names[DBField_Id], db_field_names[DBField_Price],
        db_field_names[DBField_Tag], db_field_names[DBField_Info],
        db_field_names[DBField_Datetime_Add], db_field_names[DBField_Datetime_Tx]);

    char *error_msg;

    if (sqlite3_exec(*db, str_to_cstr(t.arena, expenses_table), NULL, NULL, &error_msg)) {
        migi_log(Log_Error, "Failed to create table 'expenses': '%s'", error_msg);
        goto end;
    }

    Str funds_table = S(
        "create table if not exists funds("
          " id integer primary key not null,"
          " name varchar not null unique,"
          " amount_default integer not null,"
          " amount_total integer not null default 0,"
          " info varchar,"
          " datetime datetime default current_timestamp);");

    if (sqlite3_exec(*db, str_to_cstr(t.arena, funds_table), NULL, NULL, &error_msg)) {
        migi_log(Log_Error, "Failed to create table 'funds': '%s'", error_msg);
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
    sqlite3_stmt *stmt = NULL;
    const char *tail_ptr;
    err = sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, &tail_ptr);
    if (err) {
        const char *error_msg = sqlite3_errmsg(db);
        migi_log(Log_Error, "Failed to prepare query: '%.*s': %s", SArg(sql), error_msg);
        return false;
    }

    for (size_t i = 0; i < to_bind.length; i++) {
        err = sqlite3_bind_text(stmt, i + 1, to_bind.data[i].data, to_bind.data[i].length, SQLITE_STATIC);
        if (err) {
            migi_log(Log_Error, "Failed to bind parameter, %zu, to statement", i + 1);
            return false;
        }
    }

    do {
        err = sqlite3_step(stmt);
    } while (err == SQLITE_ROW);

    sqlite3_finalize(stmt);

    if (err != SQLITE_DONE) {
        migi_log(Log_Error, "Failed to run query: '%.*s'", SArg(sql));
        return false;
    }
    return true;
}


// TODO: make  field_by_* functions take in the table name
bool db_field_by_name(sqlite3 *db, Str name, DBField field, void *value) {
    bool found = false;
    Temp tmp = arena_temp();

    Str sql = strf(tmp.arena, "select %s from funds where name = ?;", db_field_names[field]);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;
    if (sqlite3_bind_text(stmt, 1, name.data, name.length, SQLITE_STATIC)) goto end;

    if (sqlite3_step(stmt) != SQLITE_ROW) goto end;

    // no need to extract the value if the pointer was NULL
    if (!value) {
        found = true;
        goto end;
    }

    switch (field) {
        case DBField_Id:
        case DBField_Price:
        case DBField_Fund_Amount_Default: {
            *(int64_t *)(value) = sqlite3_column_int(stmt, 0);
        } break;

        case DBField_Tag:
        case DBField_Info: {
            // TODO: is it safe to cast the return value (unsigned char *) to char *?
            const char *cstr = (const char *)sqlite3_column_text(stmt, 0);
            *(Str *)(value) = str_from_cstr(cstr);
        } break;

        case DBField_Datetime_Add:
        case DBField_Datetime_Tx: {
            DateTime *datetime = value;

            const char *cstr = (const char *)sqlite3_column_text(stmt, 0);
            Str str = str_from_cstr(cstr);

            StrCut cut = str_cut(str, S(" "));
            if (!cut.found) goto end;

            if (!date_from_str(cut.head, datetime)) goto end;
            if (!time_from_str(cut.tail, datetime)) goto end;
        } break;

        case DBField_Count:
            migi_unreachable();
        break;
    }

    found = true;
end:
    arena_temp_release(tmp);
    return found;
}


bool db_field_by_id(sqlite3 *db, int64_t id, DBField field, void *value) {
    bool found = false;
    Temp tmp = arena_temp();

    Str sql = strf(tmp.arena, "select %s from expenses where id = ?;", db_field_names[field]);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;
    if (sqlite3_bind_int(stmt, 1, id)) goto end;

    if (sqlite3_step(stmt) != SQLITE_ROW) goto end;

    // no need to extract the value if the pointer was NULL
    if (!value) {
        found = true;
        goto end;
    }

    switch (field) {
        case DBField_Id:
        case DBField_Price:
        case DBField_Fund_Amount_Default: {
            *(int64_t *)(value) = sqlite3_column_int(stmt, 0);
        } break;

        case DBField_Tag:
        case DBField_Info: {
            // TODO: is it safe to cast the return value (unsigned char *) to char *?
            const char *cstr = (const char *)sqlite3_column_text(stmt, 0);
            *(Str *)(value) = str_from_cstr(cstr);
        } break;

        case DBField_Datetime_Add:
        case DBField_Datetime_Tx: {
            DateTime *datetime = value;

            const char *cstr = (const char *)sqlite3_column_text(stmt, 0);
            Str str = str_from_cstr(cstr);

            StrCut cut = str_cut(str, S(" "));
            if (!cut.found) goto end;

            if (!date_from_str(cut.head, datetime)) goto end;
            if (!time_from_str(cut.tail, datetime)) goto end;
        } break;

        case DBField_Count:
            migi_unreachable();
        break;
    }

    found = true;
end:
    sqlite3_finalize(stmt);
    arena_temp_release(tmp);
    return found;
}


bool db_entry_exists(sqlite3 *db, int64_t id) {
    return db_field_by_id(db, id, DBField_Id, NULL);
}


bool db_run_and_output(sqlite3 *db, Str sql) {
    log_debug("Running: %.*s", SArg(sql));

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) {
        const char *error = sqlite3_errmsg(db);
        log_error("Failed to run query: %s", error);
        return false;
    }

    int ret;
    for (ret = sqlite3_step(stmt); ret == SQLITE_ROW; ret = sqlite3_step(stmt)) {
        int cols = sqlite3_data_count(stmt);
        for (int col = 0; col < cols; col++) {
            switch (sqlite3_column_type(stmt, col)) {
                case SQLITE_INTEGER: {
                    printf("%d", sqlite3_column_int(stmt, col));
                } break;

                case SQLITE_FLOAT: {
                    printf("%.2f", sqlite3_column_double(stmt, col));
                } break;

                case SQLITE3_TEXT: {
                    printf("%s", sqlite3_column_text(stmt, col));
                } break;

                case SQLITE_BLOB: {
                    printf("[BLOB]");
                } break;

                case SQLITE_NULL: {
                    printf("[NULL]");
                } break;

                default: migi_unreachable();
            }
            printf("\t");
        }
        printf("\n");
    }

    sqlite3_finalize(stmt);

    return ret == SQLITE_DONE;
}



// NOTE: parses [+-]?[0-9]+.?[0-9]* into a price in the lowest currency denomination
// defaults to an expense (negative) if no sign is provided
// Eg.  123    => -12300
//     -456    => -45600
//       25.67 => -2567
//     +42.11  =>  4211

typedef enum {
    PriceParse_Negate = bit(0),
} PriceParseFlags;

bool price_parse(Str price, int64_t *price_i64, PriceParseFlags flags) {
    StrCut cut = str_cut(price, S("."));
    int64_t price_whole = 0;
    int64_t price_frac = 0;

    if (!i64_from_str_ex(cut.head, &price_whole)) return false;
    if (cut.found && cut.tail.length != 0) {
        Str fract_part = cut.tail;

        for (size_t i = 0; i < 2; i++, str_advance(&fract_part, 1)) {
            int digit = 0;
            if (fract_part.length != 0 && between(fract_part.data[0], '0', '9')) {
                digit = fract_part.data[0] - '0';
            }
            price_frac = price_frac*10 + digit;
        }
    }

    *price_i64 = price_whole * 100 + price_frac;

    // treat no sign as a negative value
    if (flags & PriceParse_Negate) {
        if (!(str_starts_with(price, S("+")) || str_starts_with(price, S("-")))) {
            *price_i64 = -*price_i64;
        }
    }
    return true;
}


// TODO: only convert datetime to UTC when inserting into table
bool command_add(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;
    Temp tmp = arena_temp();

    unused(program_name);
    Cli cli = {0};
    Str *date   = cli_str(S("date"), S("add expense date (in 'yyyy-mm-dd' or 'today') [default: today]"), 
                              .aliases=str_span(S("d")),  .cli=&cli);
    Str *time   = cli_str(S("time"), S("add expense time (in 'hh[:mm[:ss]][am/pm]' or 'now') [default: now]"), 
                              .aliases=str_span(S("t")),  .cli=&cli);
    bool *defer = cli_bool(S("defer"), S("defer payment until next month"), .aliases=str_span(S("df")), .cli=&cli);

    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length < 2) {
        log_error("atleast 2 arguments needed for command: '%.*s'", SArg(self->name));
        goto end;
    }

    Str price_str  = strlist_pop(&cli.pos_args);
    int64_t price;
    if (!price_parse(price_str, &price, PriceParse_Negate)) {
        log_error("invalid value for price: '%.*s'", SArg(price_str));
        goto end;
    }

    Str tag  = strlist_pop(&cli.pos_args);

    StrBuilder args = {0};

    strlist_foreach(&cli.pos_args, node) {
        Str arg = node->string;
        sb_push(&args, arg);
        sb_push_char(&args, ' ');
    }
    if (args.length > 0) args.length -= 1;  // pop off the last space
    Str info = sb_to_str(&args, .no_reset=true);

    DateTime fallback = datetime_now(DateTime_Local);

    Str date_added_iso = {0};
    if (!parse_to_iso_with_default(tmp.arena, *date, *time, fallback, &date_added_iso)) goto end;

    Str date_transaction_iso = date_added_iso;
    if (*defer) {
        fallback = get_next_month(fallback);
        mem_clear_array(fallback.time, 3);
        if (!parse_to_iso_with_default(tmp.arena, *date, *time, fallback, &date_transaction_iso)) goto end;
    }

    Str sql = S("insert into expenses(price, tag, info, datetime_added, datetime_transaction) values(?, ?, ?, ?, ?);");
    // TODO: fix the TODO above db_prepare_and_run to not have to do this stupid shit
    StrSpan to_bind = str_span(strf(tmp.arena, "%"PRId64, price), tag, info, date_added_iso, date_transaction_iso);
    result = db_prepare_and_run(db, sql, to_bind);
    log_debug("Inserted: %.*s, %.*s, '%.*s'", SArg(price_str), SArg(tag), SArg(info));

end:
    arena_temp_release(tmp);
    return result;
}




void sql_push_datetime(StrBuilder *sql, DateTime datetime) {
    sb_pushf(sql, "'%04d-%02d-%02d %02d:%02d:%02d'",
            datetime.year, datetime.month, datetime.day,
            datetime.hour, datetime.min, datetime.sec);
}


// NOTE: this is an exclusive range: `[start, end)`
void sql_push_datetime_range(StrBuilder *sql, DBField datetime_field, DateTime start, DateTime end) {
    sb_pushf(sql, " %s >= ", db_field_names[datetime_field]);
    sql_push_datetime(sql, datetime_to_utc(start));
    sb_pushf(sql, " and %s < ", db_field_names[datetime_field]);
    sql_push_datetime(sql, datetime_to_utc(end));
}


void print_expenses(sqlite3_stmt *stmt, bool display_time_in_utc) {
    assert(sqlite3_data_count(stmt) == 6);

    printf("[%s]\t", sqlite3_column_text(stmt, 0));

    double expense = sqlite3_column_int(stmt, 1)/100.0;
    printf("[%c] %.2f\t", expense < 0? '-': '+', expense < 0? -expense: expense);

    printf("%s\t", sqlite3_column_text(stmt, 2));

    if (sqlite3_column_type(stmt, 3) != SQLITE_NULL) {
        printf("'%s'\t", sqlite3_column_text(stmt, 3));
    }

    // TODO: is it safe to cast the return value (unsigned char *) to char *?
    const char *datetime_iso_cstr = (const char *)sqlite3_column_text(stmt, 4);
    Str datetime_iso = str_from_cstr(datetime_iso_cstr);
    StrCut cut = str_cut(datetime_iso, S(" "));
    assertf(cut.found, "ISO time is fucked!");

    DateTime datetime = {0};
    date_from_str(cut.head, &datetime);
    time_from_str(cut.tail, &datetime);

    if (!display_time_in_utc) datetime = datetime_to_local(datetime);

    printf("%04d-%02d-%02d %02d:%02d:%02d",
        datetime.year, datetime.month, datetime.day,
        datetime.hour, datetime.min, datetime.sec);

    printf("\n");
}


// NOTE: returns the total number of parameters to be bound
int sql_push_filters(StrBuilder *sql, bool all, StrList tags, DBField datetime_field, DateTime start, DateTime end) {
    if (!all || tags.length != 0) sb_push(sql, S(" where"));

    if (!all) sql_push_datetime_range(sql, datetime_field, start, end);

    if (tags.length != 0) {
        if (!all) sb_push(sql, S(" and"));

        sb_push(sql, S(" ("));
        for (size_t i = 0; i < tags.length - 1; i++) {
            sb_push(sql, S(" tag = ? OR"));
        }
        sb_push(sql, S(" tag = ?)"));
    }

    return (int)tags.length;
}


// NOTE: Returns the index of the flag that is set, or -1 if multiple were set
bool check_mutually_exclusive(CliArg **mutually_exclusive, size_t mutually_exclusive_length, int *set_index) {
    int set = -1;
    for (size_t i = 0; i < mutually_exclusive_length; i++) {
        if (mutually_exclusive[i]->was_set) {
            if (set != -1) {
                log_error("options '-%.*s' and '-%.*s' are mutually exclusive",
                        SArg(mutually_exclusive[set]->name), SArg(mutually_exclusive[i]->name));
                return false;
            }
            set = i;
        }
    }

    if (set_index) *set_index = set;
    return true;
}


bool command_list(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    unused(program_name);

    bool result = false;
    Temp tmp = arena_temp();

    Cli cli = {0};
    bool *net  = cli_bool(S("net"), S("show net total only"),  .aliases = str_span(S("n")), .cli = &cli);
    Str *month = cli_str(S("month"), S("list expenses for month (in yyyy-mm)"), .aliases = str_span(S("m")), .cli = &cli);
    Str *day   = cli_str(S("day"), S("list expenses for day (in yyyy-mm-dd)"), .aliases = str_span(S("d")), .cli = &cli);

    StrSpan sort_fields = str_span(S("insert"), S("insertion"), S("price"), S("tag"), S("info"), S("date"));
    Str sort_fields_help = S("insert[ion]/price/tag/info/date");

    Str *sort  = cli_str(S("sort"), strf(tmp.arena, "sort by: %.*s", SArg(sort_fields_help)),
                             .value=S("date"), .aliases = str_span(S("s")), .cli = &cli);
    bool *desc  = cli_bool(S("desc"), S("sort in descending order"), .cli = &cli);
    bool *all   = cli_bool(S("all"), S("list out all entries"), .aliases = str_span(S("a")), .cli = &cli);
    bool *utc   = cli_bool(S("utc"), S("display time in UTC"), .cli = &cli);
    bool *today = cli_bool(S("today"), S("filter entries from today"), .aliases = str_span(S("td")), .cli = &cli);

    StrList *tag = cli_list(S("tag"), S("filter by tags"), .cli = &cli);

    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) goto end;

    if (sort->length != 0) {
        if (!str_eq_any_span(*sort, sort_fields)) {
            log_error("invalid field to sort by, supported fields: %.*s", SArg(sort_fields_help));
            goto end;
        }

        // Converting user facing names to DB fields
        if (str_eq(*sort, S("date"))) {
            *sort = S("datetime_added");
        } else if (str_eq(*sort, S("insert")) || str_eq(*sort, S("insertion")))  {
            *sort = S("id");
        }
    }

    CliArg *mutually_exclusive[] = {
        cli_arg_from_var(all),
        cli_arg_from_var(month),
        cli_arg_from_var(day),
        cli_arg_from_var(today),
    };
    if (!check_mutually_exclusive(mutually_exclusive, array_len(mutually_exclusive), NULL)) goto end;

    if (clic_help_was_set(&cli)) {
        result = true;
        goto end;
    }

    // TODO: clean up the logic a bit here
    // For example, the else branch of checking whether if its the last_working_day_current_month
    // is the same as in the case when a -month flag is provided down below
    DateTime now = datetime_now(DateTime_Local);
    mem_clear_array(now.time, array_len(now.time));

    int16_t last_working_day_current_month = last_working_day_of_month(now);

    DateTime range_start, range_end;
    if (now.day == last_working_day_current_month) {
        range_start   = now;
        range_end     = get_next_month(now);
        range_end.day = last_working_day_of_month(range_end);

    } else {
        range_start     = get_prev_month(now);
        range_start.day = last_working_day_of_month(range_start);

        range_end     = now;
        range_end.day = last_working_day_current_month;
    }


    if (month->length != 0 || day->length != 0) {
        DateTime datetime = {0};

        if (month->length != 0) {
            datetime = now;
            datetime.day      = 1;

            if (!parse_month(*month, &datetime)) {
                log_error("Invalid date format: '%.*s', must be a short month name or [yyyy-]mm", SArg(*month));
                goto end;
            }

            range_start      = get_prev_month(datetime);
            range_start.day  = last_working_day_of_month(range_start);

            range_end        = datetime;
            range_end.day    = last_working_day_of_month(datetime);

        } else if (day->length != 0) {
            if (!date_from_str(*day, &datetime)) {
                log_error("Invalid date format: '%.*s', must be in [yyyy-[mm-]]dd", SArg(*day));
                goto end;
            }
            range_start = datetime;
            range_end   = get_next_day(datetime);
        }
    }

    if (*today) {
        range_start = now;
        range_end   = get_next_day(range_start);
    }

    StrBuilder sql = {.arena=tmp.arena};

    double net_balance = 0;
    {
        sb_push(&sql, S("select sum(price) from expenses"));
        int params = sql_push_filters(&sql, *all, *tag, DBField_Datetime_Tx, range_start, range_end);
        sb_push(&sql, ";");

        Str sql_str = sb_to_str(&sql);
        sqlite3_stmt *stmt = NULL;
        if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;

        int count = 0;
        strlist_foreach(tag, node) {
            Str tag_str= node->string;
            if (sqlite3_bind_text(stmt, ++count, tag_str.data, tag_str.length, SQLITE_STATIC)) goto end;
        }
        assert(count == params);

        int ret = sqlite3_step(stmt);
        while (ret == SQLITE_ROW) {
            net_balance = sqlite3_column_int(stmt, 0) / 100.0;
            ret = sqlite3_step(stmt);
        }
        sqlite3_finalize(stmt);
        if (ret != SQLITE_DONE) goto end;
    }

    if (!*net) {
        sb_push(&sql, S("select * from expenses"));
        int params = sql_push_filters(&sql, *all, *tag, DBField_Datetime_Add, range_start, range_end);
        sb_pushf(&sql, " order by %.*s", SArg(*sort));
        if (*desc) sb_push(&sql, S(" desc"));

        sb_push(&sql, S(";"));

        Str sql_str = sb_to_str(&sql);
        log_debug("Running: '%.*s'", SArg(sql_str));
        sqlite3_stmt *stmt = NULL;
        if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;

        int count = 0;
        strlist_foreach(tag, node) {
            Str tag_str = node->string;
            if (sqlite3_bind_text(stmt, ++count, tag_str.data, tag_str.length, SQLITE_STATIC)) goto end;
        }
        assert(count == params);

        int ret = sqlite3_step(stmt);
        while (ret == SQLITE_ROW) {
            print_expenses(stmt, *utc);
            ret = sqlite3_step(stmt);
        }
        sqlite3_finalize(stmt);
        if (ret != SQLITE_DONE) goto end;
    }

    if (net_balance != 0) printf("NET BALANCE: %.2f", net_balance);
    printf("\n");

    result = true;
end:
    arena_temp_release(tmp);
    return result;
}


bool command_edit(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    unused(program_name);
    bool result = false;

    Cli cli = {0};
    int64_t *id     = cli_i64(S("id"),    S("id to edit"), .aliases = str_span(S("i")),  .cli = &cli);
    Str *price      = cli_str(S("price"), S("set price"),  .aliases = str_span(S("p")),  .cli = &cli);
    Str *tag        = cli_str(S("tag"),   S("set tag"),    .cli = &cli);
    Str *info       = cli_str(S("info"),  S("set info"),   .aliases = str_span(S("in")), .cli = &cli);

    Str *date       = cli_str(S("date"),  S("set date (in '[yyyy-[mm-]]dd')"),   .aliases = str_span(S("d")),  .cli = &cli);
    Str *time       = cli_str(S("time"),  S("set time (in 'hh[:mm[:ss]][am/pm]')"),   .aliases = str_span(S("t")),  .cli = &cli);

    StrList *all    = cli_list(S("all"),  S("edit all"),   .aliases = str_span(S("a")),  .cli = &cli);
    StrList *delete = cli_list(S("delete"), S("delete entries"),  .aliases = str_span(S("del")), .cli = &cli);

    bool *clear_info = cli_bool(S("clear-info"),  S("clear info field"),  .aliases = str_span(S("ci")), .cli = &cli);

    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;


    CliArg *mutually_exclusive[] = {
        cli_arg_from_var(id), cli_arg_from_var(delete)
    };

    if (!check_mutually_exclusive(mutually_exclusive, array_len(mutually_exclusive), NULL)) return false;

    Temp tmp = arena_temp();
    sqlite3_stmt *stmt = NULL;

    if (delete->length != 0) {
        StrBuilder sql = {.arena=tmp.arena};
        sb_push(&sql, S("delete from expenses where id in ("));

        int count = 0;
        strlist_foreach(delete, del_id_node) {
            int64_t del_id = i64_from_str(del_id_node->string);
            if (!db_entry_exists(db, del_id)) {
                log_error("invalid id passed to option '-%.*s': '%"PRId64"'", SArg(cli_var_name(delete)), del_id);
                goto end;
            }

            if (count > 0) sb_push(&sql, ",");
            sb_push(&sql, del_id);
            count++;
        }
        sb_push(&sql, ");");
        sb_push_null(&sql);

        log_debug("Running: %s", sql.data);
        if (sqlite3_exec(db, sql.data, NULL, NULL, NULL) != SQLITE_OK) goto end;

    } else {
        if (!db_entry_exists(db, *id)) {
            log_error("invalid id passed to option '-%.*s': '%"PRId64"'", SArg(cli_var_name(id)), *id);
            goto end;
        }

        int count = 1;
        StrBuilder sql = {0};

        sb_push(&sql, S("update expenses set "));

        int64_t price_scaled = 0;
        int price_index = 0;
        int tag_index = 0;
        int info_index = 0;
        int date_index = 0;
        Str datetime_iso = {0};

        if (all->length != 0) {
            if (cli_var_was_set(price) || cli_var_was_set(tag) || cli_var_was_set(info)) {
                log_error("option: '-%.*s' and either of '-%.*s'/'-%.*s'/'-%.*s' are mutually exclusive",
                        SArg(cli_var_name(all)), SArg(cli_var_name(price)), SArg(cli_var_name(tag)),
                        SArg(cli_var_name(info)));
                goto end;
            }

            if (all->length != 4) {
                log_error("expected at least 4 arguments to list option: '-%.*s' (price, tag, info, date in local timezone)",
                        SArg(cli_var_name(all)));
                goto end;
            }

            *price = strlist_pop(all);
            *tag   = strlist_pop(all);
            *info  = strlist_pop(all);
        }

        if (price->length != 0) {
            sb_push(&sql, S("price = ? "));
            if (!price_parse(*price, &price_scaled, PriceParse_Negate)) {
                log_error("invalid value for price: '%.*s'", SArg(*price));
            }
            price_index = count++;
        }

        if (tag->length != 0) {
            if (count > 1) sb_push(&sql, ",");
            sb_push(&sql, S("tag = ? "));
            tag_index = count++;
        }

        if (*clear_info || info->length != 0) {
            if (count > 1) sb_push(&sql, ",");
            sb_push(&sql, S("info = ? "));
            info_index = count++;
        }


        if (date->length != 0 || time->length != 0) {
            DateTime fallback;
            assertf(db_field_by_id(db, *id, DBField_Datetime_Add, &fallback), "id has already been validated so this cant fail");
            fallback = datetime_to_local(fallback);

            // Sets the date to today, so that partial date edits work as expected
            DateTime now = datetime_now(DateTime_Local);
            memcpy(fallback.date, now.date, array_len(fallback.date));
            if (!parse_to_iso_with_default(tmp.arena, *date, *time, fallback, &datetime_iso)) goto end;

            if (count > 1) sb_push(&sql, ",");
            sb_push(&sql, S("datetime_added = ? "));
            date_index = count++;
        }

        sb_push(&sql, S("where id = ?;"));

        Str sql_str = sb_to_str(&sql);
        if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;

        if (price->length != 0) {
            if (sqlite3_bind_int(stmt, price_index, price_scaled)) goto end;
        }
        if (tag->length != 0) {
            if (sqlite3_bind_text(stmt, tag_index, tag->data, tag->length, SQLITE_STATIC)) goto end;
        }
        if (info->length != 0) {
            if (sqlite3_bind_text(stmt, info_index, info->data, info->length, SQLITE_STATIC)) goto end;
        }
        if (*clear_info) {
            if (sqlite3_bind_null(stmt, info_index)) goto end;
        }
        if (datetime_iso.length != 0) {
            if (sqlite3_bind_text(stmt, date_index, datetime_iso.data, datetime_iso.length, SQLITE_STATIC)) goto end;
        }

        if (sqlite3_bind_int(stmt, count, *id)) goto end;
        if (sqlite3_step(stmt) == SQLITE_ERROR) goto end;
    }

    result = true;
end:
    if (sqlite3_finalize(stmt) != SQLITE_OK) {
        result = false;
        migi_log(Log_Error, "Failed to run query: '%s'", sqlite3_sql(stmt));
    }
    arena_temp_release(tmp);
    return result;
}


bool command_search(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;

    Cli cli = {0};
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length == 0) {
        log_error("at least 1 search term is required");
        return false;
    }

    sqlite3_stmt *stmt = NULL;
    Str sql = S("select * from expenses where tag like '%' || ? || '%' or info like '%' || ? || '%'");
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;

    strlist_foreach(&cli.pos_args, args) {
        Str search = args->string;

        if (sqlite3_reset(stmt)) goto end;
        if (sqlite3_bind_text(stmt, 1, search.data, search.length, SQLITE_STATIC)) goto end;
        if (sqlite3_bind_text(stmt, 2, search.data, search.length, SQLITE_STATIC)) goto end;

        int ret;
        for (ret = sqlite3_step(stmt); ret == SQLITE_ROW; ret = sqlite3_step(stmt)) {
            print_expenses(stmt, false);
        }
        if (ret != SQLITE_DONE) goto end;
    }

    result = true;
end:
    sqlite3_finalize(stmt);

    return result;
}


bool db_balance_for_month(sqlite3 *db, int year, Month month, int64_t *balance) {
    bool result = false;

    StrBuilder sql = {0};
    sb_push(&sql, S("select sum(price) from expenses"));

    DateTime current = (DateTime){
        .year  = (int16_t)year,
        .month = month,
        .day   = 1
    };
    DateTime start = get_prev_month(current);
    start.day = last_working_day_of_month(start);

    DateTime end = current;
    end.day = last_working_day_of_month(current);

    sb_push(&sql, S(" where"));
    sql_push_datetime_range(&sql, DBField_Datetime_Tx, start, end);
    sb_push(&sql, ";");

    Str sql_str = sb_to_str(&sql);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;

    int ret;
    for (ret = sqlite3_step(stmt); ret == SQLITE_ROW; ret = sqlite3_step(stmt)) {
        *balance = sqlite3_column_int(stmt, 0);
    }
    if (ret != SQLITE_DONE) goto end;

    result = true;
end:
    sqlite3_finalize(stmt);
    return result;
}


bool command_fund_create(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;
    Cli cli = {0};
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length < 2) {
        log_error("expected at least 2 arguments, 'name' and 'amount'");
        return false;
    }

    Str name   = strlist_pop(&cli.pos_args);
    Str amount = strlist_pop(&cli.pos_args);
    Str info   = strlist_pop(&cli.pos_args);

    int64_t amount_num;
    if (!price_parse(amount, &amount_num, 0)) {
        log_error("invalid value for price: '%.*s'", SArg(amount));
        return false;
    }

    sqlite3_stmt *stmt = NULL;
    Str sql = S("insert into funds(name, info, amount_default) values(?, ?, ?);");
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;

    int count = 1;
    if (sqlite3_bind_text(stmt, count++, name.data, name.length, SQLITE_STATIC)) goto end;
    if (sqlite3_bind_text(stmt, count++, info.data, info.length, SQLITE_STATIC)) goto end;
    if (sqlite3_bind_int(stmt, count++, amount_num)) goto end;

    log_debug("Running: %s", sqlite3_expanded_sql(stmt));

    int ret = sqlite3_step(stmt);
    while (ret == SQLITE_ROW) {
        ret = sqlite3_step(stmt);
    }

    if (ret != SQLITE_DONE) {
        if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE) {
            log_error("fund: '%.*s' already exists", SArg(name));
        }
        goto end;
    }

    result = true;
end:
    sqlite3_finalize(stmt);
    return result;
}


bool command_fund_list(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    Cli cli = {0};
    bool *utc     = cli_bool(S("utc"), S("display time in UTC"), .cli = &cli);

    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    unused(utc);
    // TODO: print proper output
    if (!db_run_and_output(db, S("select * from funds;"))) return false;
    return true;
}


bool command_fund_add(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;

    Temp tmp = arena_temp();
    sqlite3_stmt *stmt = NULL;

    Cli cli = {0};
    Str *month = cli_str(S("month"), S("add to fund from balance of month (in yyyy-mm) [default: current]"),
                                .aliases = str_span(S("m")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) goto end;


    if (cli.pos_args.length < 1) {
        log_error("expected at least 1 argument, 'name'");
        return false;
    }

    Str name = strlist_pop(&cli.pos_args);
    if (!db_field_by_name(db, name, DBField_Id, NULL)) {
        log_error("no such fund: '%.*s'", SArg(name));
        return false;
    }

    // parse amount if provided, otherwise use 0
    int64_t amount = 0;
    if (cli.pos_args.length > 0) {
        Str amount_str = strlist_pop(&cli.pos_args);
        if (!price_parse(amount_str, &amount, 0)) {
            log_error("invalid value for price: '%.*s'", SArg(amount_str));
            goto end;
        }
    }

    DateTime datetime = datetime_now(DateTime_Local);
    if (month->length != 0) {
        datetime.day = 1;
        if (!parse_month(*month, &datetime)) {
            log_error("Invalid date format: '%.*s', must be a short month name or [yyyy-]mm", SArg(*month));
            goto end;
        }
    }

    // use default amount if no amount (or 0) was provided
    if (amount == 0) {
        if (!db_field_by_name(db, name, DBField_Fund_Amount_Default, &amount)) goto end;
    }

    int64_t balance = 0;
    if (!db_balance_for_month(db, datetime.year, datetime.month, &balance)) goto end;

    if (balance < amount) {
        log_error("balance for month, %d-%d: %.2f, is lower than amount specified: %.2f",
                datetime.year, datetime.month, balance / 100.0, amount / 100.0);
        goto end;
    }

    StrBuilder sql = {.arena=tmp.arena};
    sb_push(&sql, S("update funds set amount_total = amount_total + ?"));

    sb_push(&sql, S(" where name = ?"));
    sb_push(&sql, ";");


    Str sql_str = sb_to_str(&sql);
    if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;
    if (sqlite3_bind_int64(stmt, 1, amount)) goto end;
    if (sqlite3_bind_text(stmt, 2, name.data, name.length, SQLITE_STATIC)) goto end;

    log_debug("Running: %s", sqlite3_expanded_sql(stmt));
    if (sqlite3_step(stmt) != SQLITE_DONE) goto end;


    // insert into expenses table too
    sb_pushf(&sql, "insert into expenses(price, tag, info, datetime_added, datetime_transaction)"
                    " values (?, 'fund-add', 'added to fund: %.*s', ?, ?);", SArg(name));
    sql_str = sb_to_str(&sql);
    if (sqlite3_prepare_v2(db, sql_str.data, sql_str.length, &stmt, NULL)) goto end;
    if (sqlite3_bind_int64(stmt, 1, -amount)) goto end;

    Str datetime_iso = datetime_to_iso(tmp.arena, datetime);
    if (sqlite3_bind_text(stmt, 2, datetime_iso.data, datetime_iso.length, SQLITE_STATIC)) goto end;
    if (sqlite3_bind_text(stmt, 3, datetime_iso.data, datetime_iso.length, SQLITE_STATIC)) goto end;

    log_debug("Running: %s", sqlite3_expanded_sql(stmt));
    if (sqlite3_step(stmt) != SQLITE_DONE) goto end;

    log_info("Added %.2f to fund: '%.*s'", amount/100.0, SArg(name));

end:
    sqlite3_finalize(stmt);
    arena_temp_release(tmp);
    return result;
}


bool command_sql(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    unused(program_name);
    Cli cli = {0};
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length != 1) {
        log_error("SQL query was expected");
        return false;
    }

    bool ret = db_run_and_output(db, cli.pos_args.head->string);
    if (ret) log_info("Query Executed Successfully");
    return ret;
}


bool command_import(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = false;

    Cli cli = {0};
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (cli.pos_args.length == 0) {
        log_error("at least 1 positional argument is required for command: '%.*s'", SArg(self->name));
        return false;
    }

    Temp tmp = arena_temp();
    Str to_import = str_from_file(tmp.arena, cli.pos_args.head->string);

    sqlite3_stmt *stmt = NULL;
    Str sql = S("insert into expenses(price, tag, info, datetime_added) values(?, ?, ?, ?);");
    if (sqlite3_prepare_v2(db, sql.data, sql.length, &stmt, NULL)) goto end;

    // TODO: print proper error messages
    bool error = false;
    int line_count = 0;
    strcut_foreach_opt(to_import, S("\r\n"), Cut_Any, line) {
        if (sqlite3_clear_bindings(stmt))      { error = true; continue; }

        if (line.split.length == 0) continue;
        line_count++;

        StrList fields = str_split(tmp.arena, line.split, S(","));
        if (fields.length < 2) {
            log_error("expected at least 2 fields ('price' and 'tag') in line %d", line_count);
            error = true;
            continue;
        }

        Str price_field = strlist_pop(&fields);

        const char *price_cstr = str_to_cstr(tmp.arena, price_field);
        char *endptr;
        int64_t price = strtoll(price_cstr, &endptr, 10);
        if (endptr != price_cstr + price_field.length) {
            log_error("invalid value for price: '%.*s'", SArg(price_field));
            error = true;
            continue;
        }
        if (sqlite3_bind_int(stmt, 1, price)) { error = true; continue; }

        Str tag_field = strlist_pop(&fields);
        if (sqlite3_bind_text(stmt, 2, tag_field.data, tag_field.length, SQLITE_STATIC)) { error = true; continue; }

        if (fields.length != 0) {
            Str info_field = strlist_pop(&fields);
            if (info_field.length != 0) {
                if (sqlite3_bind_text(stmt, 3, info_field.data, info_field.length, SQLITE_STATIC)) { error = true; continue; }
            }
        }

        Str date_field = str_zero();
        if (fields.length != 0)     date_field = strlist_pop(&fields);
        if (date_field.length == 0) {
            date_field = datetime_to_iso(tmp.arena, datetime_now(DateTime_Local));
        } else {
            if (!iso_date_validate(date_field)) {
                log_error("invalid format for datetime in line: %d, '%.*s', must be in 'yyyy-mm-dd hh:mm:ss'",
                          line_count, SArg(date_field));
                error = true;
                continue;
            }
        }
        if (sqlite3_bind_text(stmt, 4, date_field.data, date_field.length, SQLITE_STATIC)) { error = true; continue; }

        if (sqlite3_step(stmt) != SQLITE_DONE) { error = true; continue; }
        if (sqlite3_reset(stmt))               { error = true; continue; }
    }

    if (sqlite3_finalize(stmt) != SQLITE_OK) goto end;

    unused(program_name);

    result = !error;
end:
    arena_temp_release(tmp);
    return result;
}


int expense_to_csv(void *csv_, int cols, char **row, char **header) {
    unused(header);

    StrBuilder *csv = csv_;

    int64_t amount = strtoll(row[1], NULL, 10);
    if (amount > 0) {
        sb_pushf(csv, "+%"PRId64",", amount);
    } else {
        sb_pushf(csv, "-%"PRId64",", -amount);
    }

    for (int i = 2; i < cols - 1; i++) {
        if (row[i]) sb_push(csv, row[i]);
        sb_push(csv, ",");
    }
    sb_push(csv, row[cols - 1]);
    sb_push(csv, "\n");
    return 0;
}


bool command_export(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    bool result = true;

    Cli cli = {0};
    Str *output = cli_str(S("output"), S("output file"), .value=S("out.csv"), .aliases = str_span(S("o")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    Temp tmp = arena_temp();

    StrBuilder csv = {.arena=tmp.arena};

    char *err;
    int ret = sqlite3_exec(db, "select * from expenses", expense_to_csv, &csv, &err);
    if (ret != SQLITE_OK) {
        log_error("failed to run sql statement: %s", err);
        result = false;
    }

    if (!sb_to_file(&csv, *output)) result = false;

    unused(program_name);

    if (result) {
        log_info("Exported to: %.*s", SArg(*output));
    }

    arena_temp_release(tmp);
    return result;
}


bool command_stat(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    // TODO: add an option to show all the dates a particular fund was added to
    bool result = false;

    Cli cli = {0};
    bool *per_day = cli_bool(S("per-day"), S("calculate expenses by day"), .aliases = str_span(S("pd")), .cli = &cli);
    bool *per_tag = cli_bool(S("per-tag"), S("calculate expenses by tag"), .aliases = str_span(S("pt")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    if (*per_day) {
        Str sql = S("select substr(datetime_added, 1, 10) as day, sum(price)/100.0 as total from expenses group by substr(datetime_added, 1, 10)");
        result = db_run_and_output(db, sql);
    } else if (*per_tag) {
        Str sql = S("select tag, sum(price)/100.0 as total from expenses group by tag");
        result = db_run_and_output(db, sql);
    } else {
        log_error("either of options: '-%.*s' and '-%.*s' is required",
                SArg(cli_var_name(per_day)), SArg(cli_var_name(per_tag)));
    }


    return result;
}


bool command_version(Command *self, Str program_name, int argc, char **argv, sqlite3 *db) {
    unused(db);

    Cli cli = {0};
    bool *long_hash = cli_bool(S("long"), S("output long git commit hash instead"), .aliases = str_span(S("l")), .cli = &cli);
    bool *only_hash = cli_bool(S("hash"), S("output only git commit hash"), .aliases = str_span(S("H")), .cli = &cli);
    if (!cli_parse_args(argc, argv, .help = self->help, .executable=program_name, .ignore_first=true, .cli = &cli)) return false;

    Str hash = S(stringify(NEKKI_GIT_COMMIT_HASH));

    if (!*long_hash) hash = str_take(hash, 7);
    if (!*only_hash) fprintf(stdout, "git commit hash: ");
    fprintf(stdout, "%.*s", SArg(hash));

    return true;
}


static void print_subcommand_help(Command *commands, size_t command_length) {
    size_t longest = 0;
    for (size_t i = 0; i < command_length; i++) {
        Command *cmd = &commands[i];

        size_t total = cmd->name.length;
        span_foreach(&cmd->aliases, alias) {
            total += S(", ").length + alias->length;
        }
        longest = max_of(longest, total);
    }

    fprintf(stderr, "Available subcommands are:\n");
    for (size_t i = 0; i < command_length; i++) {
        Command *cmd = &commands[i];

        fprintf(stderr, "  %.*s", SArg(cmd->name));
        size_t total = cmd->name.length;

        StrSpan aliases = cmd->aliases;
        for (size_t j = 0; j < aliases.length; j++) {
            fprintf(stderr, ", %.*s", SArg(aliases.data[j]));
            total += S(", ").length + aliases.data[j].length;
        }

        int align = (int)(longest - total + 2);
        fprintf(stderr, ":%*.s%.*s\n", align, " ", SArg(cmd->help));
    }
    fprintf(stderr, "Use the '-help' or '-h' flags with any subcommand for more info\n");
}


int main(int argc, char **argv) {
    int result = 1;

    Temp tmp = arena_temp();
    sqlite3 *db = NULL;

    // TODO: use an env var for this instead
    Str db_path = get_cwd_executable(tmp.arena);
    db_path     = path_push(tmp.arena, db_path, S("/"), S("data.db"));
    if (!db_init(db_path, &db)) goto end;

    Command commands[] = {
        {
            .name    = S("add"),
            .help    = S("add new expense"),
            .aliases = str_span(S("a")),
            .func    = command_add,
        },
        {
            .name    = S("list"),
            .help    = S("list expenses"),
            .aliases = str_span(S("ls"), S("l")),
            .func    = command_list,
        },
        {
            .name    = S("edit"),
            .help    = S("edit expenses"),
            .aliases = str_span(S("e")),
            .func    = command_edit,
        },
        {
            .name    = S("search"),
            .help    = S("search for text in fields"),
            .aliases = str_span(S("se"), S("s")),
            .func    = command_search
        },
        {
            .name    = S("fund-create"),
            .help    = S("create funds"),
            .aliases = str_span(S("fc")),
            .func    = command_fund_create,
        },
        {
            .name    = S("fund-list"),
            .help    = S("list funds"),
            .aliases = str_span(S("fund-ls"), S("fls"), S("fl")),
            .func    = command_fund_list,
        },
        {
            .name    = S("fund-add"),
            .help    = S("add to fund"),
            .aliases = str_span(S("fa")),
            .func    = command_fund_add,
        },
        {
            .name    = S("stats"),
            .help    = S("show stats"),
            .aliases = str_span(S("stat")),
            .func    = command_stat,
        },
        {
            .name    = S("sql"),
            .help    = S("execute a SQL query on the database"),
            .func    = command_sql,
        },
        {
            .name    = S("import"),
            .help    = S("import data from a csv file in the format: 'price,tag,[info,date in ISO 8601]'"),
            .aliases = str_span(S("imp")),
            .func    = command_import,
        },
        {
            .name    = S("export"),
            .help    = S("export data to a csv file with dates in ISO 8601 format"),
            .aliases = str_span(S("exp")),
            .func    = command_export,
        },
        {
            .name    = S("version"),
            .help    = S("print version number"),
            .aliases = str_span(S("ver"), S("v")),
            .func    = command_version,
        },
    };


#ifndef DMIGI_DISABLE_ASSERTS
    // check for duplicate alias names for commands
    for (size_t i = 0; i < array_len(commands); i++) {
        span_foreach(&commands[i].aliases, alias) {
            for (size_t j = i + 1; j < array_len(commands); j++) {
                if (str_eq_any_span(*alias, commands[j].aliases)) {
                    crash_with_message("duplicate alias: '%.*s' for command: '%.*s', first declared for command: '%.*s'", 
                                        SArg(*alias), SArg(commands[j].name), SArg(commands[i].name));
                }
            }

        }
    }
#endif

    Str program_name = str_from_cstr(shift_args(argc, argv));
    if (argc == 0) {
        log_error("%.*s: no commands provided", SArg(program_name));
        print_subcommand_help(commands, array_len(commands));
        goto end;
    }

    Str command = str_from_cstr(shift_args(argc, argv));

    bool found = false;
    array_foreach(commands, cmd) {
        if (str_eq(command, cmd->name) || str_eq_any_span(command, cmd->aliases)) {
            found = true;
            Str name = strf(tmp.arena, "%.*s %.*s", SArg(program_name), SArg(cmd->name));
            result = !cmd->func(cmd, name, argc, argv, db);
            break;
        }
    }

    if (!found) {
        log_error("No such command: '%.*s'", SArg(command));
        print_subcommand_help(commands, array_len(commands));
        goto end;
    }

    result = result || !found;
end:
    sqlite3_close(db);
    arena_temp_release(tmp);
    return result;
}


/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 2025-2026 The Xastir Group
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 *
 * Look at the README for more information on the program.
 */

/* 
 * Test program for db.c functions
 * 
 * This test program tests standalone utility functions from db.c that
 * don't require complex Xastir infrastructure.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "tests/test_framework.h"
#include "interface.h"
#include "database.h"

/* Forward declarations of functions under test */
void pad_callsign(char *callsignout, char *callsignin);
int extract_speed_course(char *info, char *speed, char *course);
int extract_weather(DataRow *p_station, char *data, int compr);
int extract_signpost(char *info, char *signpost);
int extract_omnidf(char *info, char *phgd);
int decode_ax25_line(char *line, char from, int port, int dbadd);
void relay_digipeat(char *call, char *path, char *info, int port);

/* Globals that relay_digipeat() uses */
extern char relay_digipeater_calls[];
ioparam devices[MAX_IFACE_DEVICES];

/* Last call to send_agwpe_packet() */
static int agwpe_calls = 0;
static int agwpe_interface;
static int agwpe_radio_port;
static char agwpe_path[200];

/* Records the call instead of sending a frame */
void send_agwpe_packet(int xastir_interface, int RadioPort, unsigned char type,
                       unsigned char *FromCall, unsigned char *ToCall,
                       unsigned char *Path, unsigned char *Data, int length)
{
    (void)type;
    (void)FromCall;
    (void)ToCall;
    (void)Data;
    (void)length;

    agwpe_calls++;
    agwpe_interface = xastir_interface;
    agwpe_radio_port = RadioPort;
    snprintf(agwpe_path, sizeof(agwpe_path), "%s", (char *)Path);
}

/* Same behavior as split_string() in util.c */
void split_string(char *data, char *cptr[], int max, char search_char)
{
    int i;

    for (i = 0; i < max; i++)
    {
        cptr[i] = data;
        if (data != NULL && (data = strchr(data, search_char)) != NULL)
        {
            *data++ = '\0';
        }
    }
}

/* Test cases for pad_callsign() */

int test_pad_callsign_basic(void)
{
    char output[10];
    
    pad_callsign(output, "N7ABC");
    TEST_ASSERT_STR_EQ("N7ABC    ", output, 
        "Basic callsign should be padded to 9 characters");
    
    TEST_PASS("pad_callsign with basic callsign");
}

int test_pad_callsign_with_ssid(void)
{
    char output[10];
    
    pad_callsign(output, "N7ABC-15");
    TEST_ASSERT_STR_EQ("N7ABC-15 ", output, 
        "Callsign with SSID should preserve hyphen");
    
    TEST_PASS("pad_callsign with SSID");
}

int test_pad_callsign_full_length(void)
{
    char output[10];
    
    pad_callsign(output, "ABCDEF-12");
    TEST_ASSERT_STR_EQ("ABCDEF-12", output, 
        "9-character callsign should not be padded");
    
    TEST_PASS("pad_callsign with full length callsign");
}

int test_pad_callsign_empty(void)
{
    char output[10];
    
    pad_callsign(output, "");
    TEST_ASSERT_STR_EQ("         ", output, 
        "Empty callsign should produce all spaces");
    
    TEST_PASS("pad_callsign with empty string");
}

int test_pad_callsign_short(void)
{
    char output[10];
    
    pad_callsign(output, "AB");
    TEST_ASSERT_STR_EQ("AB       ", output, 
        "Short callsign should be right-padded with spaces");
    
    TEST_PASS("pad_callsign with short callsign");
}

int test_pad_callsign_invalid_chars(void)
{
    char output[10];
    
    pad_callsign(output, "N7*ABC");
    TEST_ASSERT_STR_EQ("N7 ABC   ", output, 
        "Invalid character (*) should be replaced with space");
    
    TEST_PASS("pad_callsign with invalid characters");
}

int test_pad_callsign_multiple_invalid(void)
{
    char output[10];
    
    pad_callsign(output, "AB@#CD!EF");
    TEST_ASSERT_STR_EQ("AB  CD EF", output, 
        "Multiple invalid characters should be replaced with spaces");
    
    TEST_PASS("pad_callsign with multiple invalid characters");
}

int test_pad_callsign_lowercase(void)
{
    char output[10];
    
    pad_callsign(output, "n7abc");
    TEST_ASSERT_STR_EQ("n7abc    ", output, 
        "Lowercase letters are alphanumeric and should be preserved");
    
    TEST_PASS("pad_callsign with lowercase letters");
}

int test_pad_callsign_mixed_case(void)
{
    char output[10];
    
    pad_callsign(output, "N7aBc-1");
    TEST_ASSERT_STR_EQ("N7aBc-1  ", output, 
        "Mixed case should be preserved");
    
    TEST_PASS("pad_callsign with mixed case");
}

int test_pad_callsign_numbers_only(void)
{
    char output[10];
    
    pad_callsign(output, "12345");
    TEST_ASSERT_STR_EQ("12345    ", output, 
        "Numbers-only callsign should work");
    
    TEST_PASS("pad_callsign with numbers only");
}

int test_pad_callsign_hyphen_only(void)
{
    char output[10];
    
    pad_callsign(output, "-");
    TEST_ASSERT_STR_EQ("-        ", output, 
        "Single hyphen should be preserved");
    
    TEST_PASS("pad_callsign with single hyphen");
}

int test_pad_callsign_spaces_in_input(void)
{
    char output[10];
    
    pad_callsign(output, "AB CD");
    TEST_ASSERT_STR_EQ("AB CD    ", output, 
        "Spaces in input should be converted to spaces in output");
    
    TEST_PASS("pad_callsign with spaces in input");
}

int test_pad_callsign_trailing_hyphen(void)
{
    char output[10];
    
    pad_callsign(output, "N7ABC-");
    TEST_ASSERT_STR_EQ("N7ABC-   ", output, 
        "Trailing hyphen should be preserved");
    
    TEST_PASS("pad_callsign with trailing hyphen");
}

int test_pad_callsign_leading_hyphen(void)
{
    char output[10];
    
    pad_callsign(output, "-N7ABC");
    TEST_ASSERT_STR_EQ("-N7ABC   ", output, 
        "Leading hyphen should be preserved");
    
    TEST_PASS("pad_callsign with leading hyphen");
}

int test_pad_callsign_multiple_hyphens(void)
{
    char output[10];
    
    pad_callsign(output, "A-B-C");
    TEST_ASSERT_STR_EQ("A-B-C    ", output, 
        "Multiple hyphens should be preserved");
    
    TEST_PASS("pad_callsign with multiple hyphens");
}

/* Test cases for extract_speed_course() */

int test_extract_speed_course_valid_basic(void)
{
    char info[100] = "090/036more data";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("036", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("090", course, "Course should be extracted");
    TEST_ASSERT_STR_EQ("more data", info, "Speed/course should be removed from info");
    
    TEST_PASS("extract_speed_course with valid basic format");
}

int test_extract_speed_course_valid_no_extra_data(void)
{
    char info[100] = "180/050";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("050", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("180", course, "Course should be extracted");
    TEST_ASSERT_STR_EQ("", info, "Info should be empty after extraction");
    
    TEST_PASS("extract_speed_course with exact length");
}

int test_extract_speed_course_course_zero(void)
{
    char info[100] = "000/025data";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 (format is valid)");
    TEST_ASSERT_STR_EQ("025", speed, "Speed should still be extracted");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty (000 means undefined)");
    TEST_ASSERT_STR_EQ("data", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with course=000 (undefined)");
}

int test_extract_speed_course_with_spaces(void)
{
    char info[100] = "1 0/ 25rest";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 (spaces allowed in format check)");
    // Note: The function does a second validation pass that checks if first 2 chars
    // are digits, so both speed and course will be cleared
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty (space is not digit in validation)");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty (space is not digit in validation)");
    TEST_ASSERT_STR_EQ("rest", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with spaces in numbers");
}

int test_extract_speed_course_with_periods(void)
{
    char info[100] = "123/456more";  // Use valid format first
    char speed[10];
    char course[10];
    int result;
    
    // First test with valid numeric format
    result = extract_speed_course(info, speed, course);
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("456", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("123", course, "Course should be extracted");
    
    // Now test with periods (which pass format check but fail atoi)
    strcpy(info, "1.2/3.4more");
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 (periods pass format check)");
    // atoi("1.2") = 1, which is >= 1, so we enter the else block for validation
    // The validation checks if first 2 chars are digits - they're not (position 1 is '.')
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty (period in position 1)");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty (period in position 1)");
    TEST_ASSERT_STR_EQ("more", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with periods");
}

int test_extract_speed_course_invalid_separator(void)
{
    char info[100] = "090-036data";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 0, "Should return 0 for invalid separator");
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty");
    TEST_ASSERT_STR_EQ("090-036data", info, "Info should be unchanged");
    
    TEST_PASS("extract_speed_course with invalid separator");
}

int test_extract_speed_course_too_short(void)
{
    char info[100] = "090/03";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 0, "Should return 0 for too short string");
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty");
    TEST_ASSERT_STR_EQ("090/03", info, "Info should be unchanged");
    
    TEST_PASS("extract_speed_course with too short input");
}

int test_extract_speed_course_invalid_chars(void)
{
    char info[100] = "ABC/DEFdata";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 0, "Should return 0 for invalid characters");
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty");
    TEST_ASSERT_STR_EQ("ABC/DEFdata", info, "Info should be unchanged");
    
    TEST_PASS("extract_speed_course with invalid characters");
}

int test_extract_speed_course_empty_string(void)
{
    char info[100] = "";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 0, "Should return 0 for empty string");
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty");
    TEST_ASSERT_STR_EQ("", info, "Info should be unchanged");
    
    TEST_PASS("extract_speed_course with empty string");
}

int test_extract_speed_course_max_values(void)
{
    char info[100] = "360/999end";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("999", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("360", course, "Course should be extracted");
    TEST_ASSERT_STR_EQ("end", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with maximum values");
}

int test_extract_speed_course_leading_zeros(void)
{
    char info[100] = "001/002text";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("002", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("001", course, "Course should be extracted");
    TEST_ASSERT_STR_EQ("text", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with leading zeros");
}

int test_extract_speed_course_mixed_valid_chars(void)
{
    char info[100] = "1.0/0 5data";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 (periods and spaces allowed in format)");
    // Second validation pass checks first 2 chars for digits, so both will be cleared
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty (space in first 2 chars)");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty (period in first 2 chars)");
    TEST_ASSERT_STR_EQ("data", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with mixed valid characters");
}

int test_extract_speed_course_partial_match(void)
{
    char info[100] = "123/45Xrest";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 0, "Should return 0 for partial invalid match");
    TEST_ASSERT_STR_EQ("", speed, "Speed should be empty");
    TEST_ASSERT_STR_EQ("", course, "Course should be empty");
    TEST_ASSERT_STR_EQ("123/45Xrest", info, "Info should be unchanged");
    
    TEST_PASS("extract_speed_course with partial match");
}

int test_extract_speed_course_long_string(void)
{
    char info[100] = "270/045this is a long additional string";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("045", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("270", course, "Course should be extracted");
    TEST_ASSERT_STR_EQ("this is a long additional string", info, 
        "Rest of string should remain");
    
    TEST_PASS("extract_speed_course with long additional data");
}

int test_extract_speed_course_course_001(void)
{
    char info[100] = "001/100end";
    char speed[10];
    char course[10];
    int result;
    
    result = extract_speed_course(info, speed, course);
    
    TEST_ASSERT(result == 1, "Should return 1 for valid format");
    TEST_ASSERT_STR_EQ("100", speed, "Speed should be extracted");
    TEST_ASSERT_STR_EQ("001", course, "Course 001 is valid (>0)");
    TEST_ASSERT_STR_EQ("end", info, "Info should be updated");
    
    TEST_PASS("extract_speed_course with course=001 (minimum valid)");
}

/* Test cases for extract_signpost() */

int test_extract_signpost_1char(void)
{
    char info[100] = "{A}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should return 1 for 1-char signpost");
    TEST_ASSERT_STR_EQ("A", signpost, "1-char signpost should be extracted");
    TEST_ASSERT_STR_EQ("", info, "Signpost token should be removed from info");

    TEST_PASS("extract_signpost with 1-char text");
}

int test_extract_signpost_2char(void)
{
    char info[100] = "{AB}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should return 1 for 2-char signpost");
    TEST_ASSERT_STR_EQ("AB", signpost, "2-char signpost should be extracted");
    TEST_ASSERT_STR_EQ("", info, "Signpost token should be removed from info");

    TEST_PASS("extract_signpost with 2-char text");
}

int test_extract_signpost_3char(void)
{
    char info[100] = "{ABC}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should return 1 for 3-char signpost");
    TEST_ASSERT_STR_EQ("ABC", signpost, "3-char signpost should be extracted");
    TEST_ASSERT_STR_EQ("", info, "Signpost token should be removed from info");

    TEST_PASS("extract_signpost with 3-char text");
}

int test_extract_signpost_digits(void)
{
    char info[100] = "{123}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should return 1 for numeric signpost");
    TEST_ASSERT_STR_EQ("123", signpost, "Numeric signpost should be extracted");
    TEST_ASSERT_STR_EQ("", info, "Signpost token should be removed from info");

    TEST_PASS("extract_signpost with numeric text");
}

/* This is the regression test for issue #259: altitude precedes signpost text */
int test_extract_signpost_after_altitude_string(void)
{
    /* After extract_altitude() strips /A=000100, the remaining comment is "{XY}".
     * But we also verify the new implementation handles the full string directly,
     * i.e. {xxx} does not have to be at position 0. */
    char info[100] = "/A=000100{XY}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should find signpost even when altitude precedes it");
    TEST_ASSERT_STR_EQ("XY", signpost, "Signpost text should be extracted");
    TEST_ASSERT_STR_EQ("/A=000100", info, "Only signpost token should be removed");

    TEST_PASS("extract_signpost with altitude prefix (issue 259 regression)");
}

int test_extract_signpost_not_at_start(void)
{
    char info[100] = "some comment {Z}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 1, "Should find signpost not at start of string");
    TEST_ASSERT_STR_EQ("Z", signpost, "Signpost text should be extracted");
    TEST_ASSERT_STR_EQ("some comment ", info, "Prefix should remain, token removed");

    TEST_PASS("extract_signpost with signpost not at start");
}

int test_extract_signpost_empty_string(void)
{
    char info[100] = "";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 0, "Should return 0 for empty string");
    TEST_ASSERT_STR_EQ("", signpost, "Signpost should be empty");
    TEST_ASSERT_STR_EQ("", info, "Info should be unchanged");

    TEST_PASS("extract_signpost with empty string");
}

int test_extract_signpost_no_signpost(void)
{
    char info[100] = "just a plain comment";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 0, "Should return 0 when no signpost present");
    TEST_ASSERT_STR_EQ("", signpost, "Signpost should be empty");
    TEST_ASSERT_STR_EQ("just a plain comment", info, "Info should be unchanged");

    TEST_PASS("extract_signpost with no signpost token");
}

int test_extract_signpost_too_long(void)
{
    char info[100] = "{ABCD}";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 0, "Should return 0 for 4-char signpost (max is 3)");
    TEST_ASSERT_STR_EQ("", signpost, "Signpost should be empty");

    TEST_PASS("extract_signpost with too-long token (4 chars)");
}

int test_extract_signpost_no_close_brace(void)
{
    char info[100] = "{ABC";
    char signpost[10];
    int result;

    result = extract_signpost(info, signpost);

    TEST_ASSERT(result == 0, "Should return 0 when closing brace is missing");
    TEST_ASSERT_STR_EQ("", signpost, "Signpost should be empty");
    TEST_ASSERT_STR_EQ("{ABC", info, "Info should be unchanged");

    TEST_PASS("extract_signpost with missing closing brace");
}

/* Test cases for extract_omnidf().
 *
 * extract_omnidf() parses a "DFSshgd/" APRS data extension: s=strength,
 * h=height, g=gain, d=directivity.  Strength, gain and directivity are digits
 * 0-9, but the APRS spec gives the height code NO upper limit -- codes above
 * '9' (':' = 10240 ft, ';' = 20480 ft, ...) describe balloons, aircraft and
 * satellites.  So extract_omnidf() must accept a non-digit height while still
 * rejecting a non-digit in the digit-only fields.  (The DoS from a huge height
 * is handled downstream, by the fill-loop cap in draw_DF_circle(), not by
 * rejecting the packet here.)
 */
int test_extract_omnidf_valid(void)
{
    char info[100] = "DFS2360/";
    char phgd[10];
    int result;

    result = extract_omnidf(info, phgd);

    TEST_ASSERT(result == 1, "Should return 1 for a valid all-digit DFS extension");
    TEST_ASSERT_STR_EQ("DFS2360", phgd, "phgd should hold the 7-char DFS extension");
    TEST_ASSERT_STR_EQ("", info, "DFS extension should be removed from info");

    TEST_PASS("extract_omnidf accepts a valid DFS extension");
}

int test_extract_omnidf_extended_height(void)
{
    char info[100] = "DFS2:60/";    // height ':' = 10240 ft: valid extended code
    char phgd[10];
    int result;

    result = extract_omnidf(info, phgd);

    TEST_ASSERT(result == 1, "Should accept an extended (non-digit) height code");
    TEST_ASSERT_STR_EQ("DFS2:60", phgd, "phgd should hold the extended DFS extension");
    TEST_ASSERT_STR_EQ("", info, "DFS extension should be removed from info");

    TEST_PASS("extract_omnidf accepts an extended height code");
}

int test_extract_omnidf_nondigit_gain(void)
{
    char info[100] = "DFS23X0/";    // gain 'X' is not a digit: must be rejected
    char phgd[10];
    int result;

    result = extract_omnidf(info, phgd);

    TEST_ASSERT(result == 0, "Should reject a non-digit gain (a digit-only field)");
    TEST_ASSERT_STR_EQ("", phgd, "phgd should be empty when rejected");
    TEST_ASSERT_STR_EQ("DFS23X0/", info, "Info should be unchanged when rejected");

    TEST_PASS("extract_omnidf rejects a non-digit gain");
}

/* Test cases for extract_weather() wind fields.
 *
 * A weather report starts with the wind as "ddd/sss" in degrees and knots.
 * A direction of 000 is used for calm wind or an unknown direction, and the
 * speed next to it is still valid.
 */

static WeatherRow *decode_weather(DataRow *station, const char *report)
{
    char data[100];

    memset(station, 0, sizeof(*station));
    snprintf(data, sizeof(data), "%s", report);

    return extract_weather(station, data, 0) ? station->weather_data : NULL;
}

int test_extract_weather_calm_wind(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, "000/000g001t045r000p000P000h92b10123");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("000", weather->wx_speed, "Calm wind should have a speed of zero");
    TEST_ASSERT_STR_EQ("", weather->wx_course, "Calm wind should have no direction");
    TEST_ASSERT_STR_EQ("001", weather->wx_gust, "Gust should be extracted");
    TEST_ASSERT_STR_EQ("045", weather->wx_temp, "Temperature should be extracted");
    free(weather);

    TEST_PASS("extract_weather keeps the speed of a calm wind");
}

int test_extract_weather_unknown_direction(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, "000/010g015t045r000p000P000h92b10123");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("012", weather->wx_speed, "10 knots should be 12 mph");
    TEST_ASSERT_STR_EQ("", weather->wx_course, "Direction should be unknown");
    free(weather);

    TEST_PASS("extract_weather keeps the speed without a direction");
}

int test_extract_weather_calm_wind_snow(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, "000/000g001t028r000p000P000h92b10123s004");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("000", weather->wx_speed, "Snowfall should not be used as wind speed");
    TEST_ASSERT_STR_EQ("004", weather->wx_snow, "Snowfall should be extracted");
    free(weather);

    TEST_PASS("extract_weather does not take snowfall for wind");
}

int test_extract_weather_no_wind_data(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, ".../...g...t045r000p000P000h92b10123");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("", weather->wx_speed, "Missing wind should have no speed");
    TEST_ASSERT_STR_EQ("", weather->wx_course, "Missing wind should have no direction");
    TEST_ASSERT_STR_EQ("045", weather->wx_temp, "Temperature should be extracted");
    free(weather);

    TEST_PASS("extract_weather leaves missing wind empty");
}

int test_extract_weather_course_speed_fields(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, "c220s004g005t077r000p000P000h50b09900");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("004", weather->wx_speed, "Speed is already in mph");
    TEST_ASSERT_STR_EQ("220", weather->wx_course, "Direction should be extracted");
    free(weather);

    TEST_PASS("extract_weather reads the c and s fields");
}

int test_extract_weather_parked_station(void)
{
    DataRow station;
    WeatherRow *weather = decode_weather(&station, "000/000c180s005g010t045h50");

    TEST_ASSERT(weather != NULL, "Should be a weather report");
    TEST_ASSERT_STR_EQ("005", weather->wx_speed, "Speed should come from the s field");
    TEST_ASSERT_STR_EQ("180", weather->wx_course, "Direction should come from the c field");
    free(weather);

    TEST_PASS("extract_weather prefers the c and s fields to 000/000");
}

/* Test cases for decode_ax25_line() line-ending stripping.
 *
 * Each line starts one byte into its buffer, after a sentinel byte, so
 * a write to line[-1] changes the sentinel.  dbadd is 0, so a line that
 * doesn't parse returns before reaching the database.
 */

int test_decode_ax25_line_empty_line(void)
{
    /* sentinel, then the line */
    char after_lf[]     = "\n";        /* line is "" */
    char after_cr[]     = "\r";        /* line is "" */
    char lone_newline[] = "\r\n";      /* line is "\n", "" once stripped */

    decode_ax25_line(after_lf + 1, 'T', -1, 0);
    decode_ax25_line(after_cr + 1, 'T', -1, 0);
    decode_ax25_line(lone_newline + 1, 'T', -1, 0);

    TEST_ASSERT(after_lf[0] == '\n', "Byte before an empty line should be unchanged");
    TEST_ASSERT(after_cr[0] == '\r', "Byte before an empty line should be unchanged");
    TEST_ASSERT(lone_newline[0] == '\r', "Byte before a lone newline should be unchanged");
    TEST_ASSERT(lone_newline[1] == '\0', "Lone newline should be stripped");

    TEST_PASS("decode_ax25_line leaves the byte before an empty line alone");
}

int test_decode_ax25_line_strips_crlf(void)
{
    char line[] = "N0CALL\r\n";

    decode_ax25_line(line, 'T', -1, 0);

    TEST_ASSERT_STR_EQ("N0CALL", line, "Trailing CR LF should be stripped");

    TEST_PASS("decode_ax25_line strips a trailing CR LF");
}

/* Test cases for relay_digipeat() */

/*
 * The Radio Port setting counts from 1.  The AGWPE header counts from 0, so
 * send_agwpe_packet() must be given the setting minus 1.
 */
int test_relay_digipeat_agwpe_radio_port(void)
{
    char path[] = "APRS,WIDE1-1,WIDE2-1";

    strcpy(relay_digipeater_calls, "WIDE1-1");
    devices[2].device_type = DEVICE_NET_AGWPE;
    devices[2].transmit_data = 1;
    devices[2].relay_digipeat = 1;
    strcpy(devices[2].device_host_filter_string, "3");

    relay_digipeat("N0CALL", path, "!test", 2);

    TEST_ASSERT(agwpe_calls == 1, "One packet should be digipeated");
    TEST_ASSERT(agwpe_interface == 2, "Packet should go out the interface it came in on");
    TEST_ASSERT_STR_EQ("TEST*,WIDE2-1", agwpe_path, "Our call should replace WIDE1-1");
    TEST_ASSERT(agwpe_radio_port == 2, "Radio Port 3 should be sent as AGWPE port 2");

    TEST_PASS("relay_digipeat uses the configured AGWPE radio port");
}

/* Test runner */
typedef struct {
    const char *name;
    int (*func)(void);
} test_case_t;

int main(int argc, char *argv[])
{
    test_case_t tests[] = {
        /* pad_callsign tests */
        {"pad_callsign_basic", test_pad_callsign_basic},
        {"pad_callsign_with_ssid", test_pad_callsign_with_ssid},
        {"pad_callsign_full_length", test_pad_callsign_full_length},
        {"pad_callsign_empty", test_pad_callsign_empty},
        {"pad_callsign_short", test_pad_callsign_short},
        {"pad_callsign_invalid_chars", test_pad_callsign_invalid_chars},
        {"pad_callsign_multiple_invalid", test_pad_callsign_multiple_invalid},
        {"pad_callsign_lowercase", test_pad_callsign_lowercase},
        {"pad_callsign_mixed_case", test_pad_callsign_mixed_case},
        {"pad_callsign_numbers_only", test_pad_callsign_numbers_only},
        {"pad_callsign_hyphen_only", test_pad_callsign_hyphen_only},
        {"pad_callsign_spaces_in_input", test_pad_callsign_spaces_in_input},
        {"pad_callsign_trailing_hyphen", test_pad_callsign_trailing_hyphen},
        {"pad_callsign_leading_hyphen", test_pad_callsign_leading_hyphen},
        {"pad_callsign_multiple_hyphens", test_pad_callsign_multiple_hyphens},
        /* extract_speed_course tests */
        {"extract_speed_course_valid_basic", test_extract_speed_course_valid_basic},
        {"extract_speed_course_valid_no_extra_data", test_extract_speed_course_valid_no_extra_data},
        {"extract_speed_course_course_zero", test_extract_speed_course_course_zero},
        {"extract_speed_course_with_spaces", test_extract_speed_course_with_spaces},
        {"extract_speed_course_with_periods", test_extract_speed_course_with_periods},
        {"extract_speed_course_invalid_separator", test_extract_speed_course_invalid_separator},
        {"extract_speed_course_too_short", test_extract_speed_course_too_short},
        {"extract_speed_course_invalid_chars", test_extract_speed_course_invalid_chars},
        {"extract_speed_course_empty_string", test_extract_speed_course_empty_string},
        {"extract_speed_course_max_values", test_extract_speed_course_max_values},
        {"extract_speed_course_leading_zeros", test_extract_speed_course_leading_zeros},
        {"extract_speed_course_mixed_valid_chars", test_extract_speed_course_mixed_valid_chars},
        {"extract_speed_course_partial_match", test_extract_speed_course_partial_match},
        {"extract_speed_course_long_string", test_extract_speed_course_long_string},
        {"extract_speed_course_course_001", test_extract_speed_course_course_001},
        /* extract_signpost tests */
        {"extract_signpost_1char", test_extract_signpost_1char},
        {"extract_signpost_2char", test_extract_signpost_2char},
        {"extract_signpost_3char", test_extract_signpost_3char},
        {"extract_signpost_digits", test_extract_signpost_digits},
        {"extract_signpost_after_altitude_string", test_extract_signpost_after_altitude_string},
        {"extract_signpost_not_at_start", test_extract_signpost_not_at_start},
        {"extract_signpost_empty_string", test_extract_signpost_empty_string},
        {"extract_signpost_no_signpost", test_extract_signpost_no_signpost},
        {"extract_signpost_too_long", test_extract_signpost_too_long},
        {"extract_signpost_no_close_brace", test_extract_signpost_no_close_brace},
        /* extract_omnidf tests */
        {"extract_omnidf_valid", test_extract_omnidf_valid},
        {"extract_omnidf_extended_height", test_extract_omnidf_extended_height},
        {"extract_omnidf_nondigit_gain", test_extract_omnidf_nondigit_gain},
        /* extract_weather tests */
        {"extract_weather_calm_wind", test_extract_weather_calm_wind},
        {"extract_weather_unknown_direction", test_extract_weather_unknown_direction},
        {"extract_weather_calm_wind_snow", test_extract_weather_calm_wind_snow},
        {"extract_weather_no_wind_data", test_extract_weather_no_wind_data},
        {"extract_weather_course_speed_fields", test_extract_weather_course_speed_fields},
        {"extract_weather_parked_station", test_extract_weather_parked_station},
        /* decode_ax25_line tests */
        {"decode_ax25_line_empty_line", test_decode_ax25_line_empty_line},
        {"decode_ax25_line_strips_crlf", test_decode_ax25_line_strips_crlf},
        /* relay_digipeat tests */
        {"relay_digipeat_agwpe_radio_port", test_relay_digipeat_agwpe_radio_port},
        {NULL, NULL}
    };

    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <test_name>\n", argv[0]);
        fprintf(stderr, "Available tests:\n");
        for (int i = 0; tests[i].name != NULL; i++)
        {
            fprintf(stderr, "  %s\n", tests[i].name);
        }
        return 1;
    }

    const char *test_name = argv[1];

    /* Run the requested test */
    for (int i = 0; tests[i].name != NULL; i++)
    {
        if (strcmp(test_name, tests[i].name) == 0)
        {
            return tests[i].func();
        }
    }

    fprintf(stderr, "Unknown test: %s\n", test_name);
    return 1;
}

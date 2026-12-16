// Resource and command IDs shared by the resource script and the C++ sources.
#pragma once

// Resources
#define IDR_MAINMENU            101
#define IDR_ACCEL               102
#define IDI_APPICON             103

// Dialog templates
#define IDD_PASSWORD            201
#define IDD_EXTRACT             202
#define IDD_ADD                 203

// File menu
#define ID_FILE_OPEN            40001
#define ID_FILE_CLOSE           40002
#define ID_FILE_EXIT            40003

// Archive menu
#define ID_ARCHIVE_EXTRACT      40010
#define ID_ARCHIVE_EXTRACT_ALL  40011
#define ID_ARCHIVE_TEST         40012
#define ID_ARCHIVE_TEST_ALL     40013
#define ID_ARCHIVE_ADD          40014
#define ID_ARCHIVE_ABORT        40015

// View menu
#define ID_VIEW_BROWSE          40020
#define ID_VIEW_VERSIONS        40021
#define ID_VIEW_LOG             40022
#define ID_VIEW_SETTINGS        40023
#define ID_VIEW_BROWSE_ARCHIVE  40024
#define ID_VIEW_SHOWALL         40025
#define ID_VIEW_REFRESH         40026

// Help menu
#define ID_HELP_ABOUT           40030

// Context (right-click) menus, built at run time
#define IDM_CTX_EXTRACT_SELECTED 41001
#define IDM_CTX_EXTRACT_LATEST   41002
#define IDM_CTX_TEST             41003
#define IDM_CTX_TEST_ALL         41004
#define IDM_CTX_OPEN             41005
#define IDM_CTX_REFRESH          41006
#define IDM_CTX_ADD_TO_ZPAQ      41007

// Main window controls
#define IDC_TAB                 1001
#define IDC_TOOLBAR             1002
#define IDC_STATUSBAR           1003

// Browse view controls
#define IDC_BROWSE_DRIVE        1101
#define IDC_BROWSE_PATH         1102
#define IDC_BROWSE_UP           1103
#define IDC_BROWSE_REFRESH      1104
#define IDC_BROWSE_BACK         1105
#define IDC_BROWSE_FILTER_LABEL 1106
#define IDC_BROWSE_FILTER       1107
#define IDC_BROWSE_INFO         1108
#define IDC_BROWSE_LIST         1109
#define IDC_BROWSE_GO           1110

// Versions view controls
#define IDC_VER_INFO            1201
#define IDC_VER_FILTER_LABEL    1202
#define IDC_VER_FILTER          1203
#define IDC_VER_SHOWALL         1204
#define IDC_VER_LIST            1205
#define IDC_VER_TRACKBAR        1206
#define IDC_VER_TRACKLABEL      1207

// Log view controls
#define IDC_LOG_PROGRESS        1301
#define IDC_LOG_EDIT            1302

// Password dialog controls
#define IDC_PW_LABEL            2001
#define IDC_PW_EDIT             2002
#define IDC_PW_REMEMBER         2003

// Extract dialog controls
#define IDC_EX_SUMMARY          2101
#define IDC_EX_DEST_LABEL       2102
#define IDC_EX_DEST             2103
#define IDC_EX_BROWSE           2104
#define IDC_EX_UNTIL_LABEL      2105
#define IDC_EX_UNTIL            2106
#define IDC_EX_FIND_LABEL       2107
#define IDC_EX_FIND             2108
#define IDC_EX_REPLACE_LABEL    2109
#define IDC_EX_REPLACE          2110
#define IDC_EX_FORCE            2111
#define IDC_EX_SELECTED         2112
#define IDC_EX_ALL              2113
#define IDC_EX_ALLVERSIONS      2114
#define IDC_EX_NOTE             2115

// Add to Archive dialog controls
#define IDC_ADD_SUMMARY         2201
#define IDC_ADD_ARCHIVE_LABEL   2202
#define IDC_ADD_ARCHIVE         2203
#define IDC_ADD_BROWSE_ARCHIVE  2204
#define IDC_ADD_SOURCES_LABEL   2205
#define IDC_ADD_FILES           2206
#define IDC_ADD_ADD_FILES       2207
#define IDC_ADD_ADD_FOLDER      2208
#define IDC_ADD_REMOVE          2209
#define IDC_ADD_LEVEL_LABEL     2210
#define IDC_ADD_LEVEL           2211
#define IDC_ADD_THREADS_LABEL   2212
#define IDC_ADD_THREADS         2213
#define IDC_ADD_AUTO_LABEL      2214
#define IDC_ADD_FORCE           2215
#define IDC_ADD_LONGPATH        2216
#define IDC_ADD_VERBOSE         2217
#define IDC_ADD_AES_LABEL       2218
#define IDC_ADD_AES             2219
#define IDC_ADD_FRANZEN_LABEL   2220
#define IDC_ADD_FRANZEN         2221
#define IDC_ADD_TO_LABEL        2222
#define IDC_ADD_TO              2223
#define IDC_ADD_FIND_LABEL      2224
#define IDC_ADD_FIND            2225
#define IDC_ADD_REPLACE_LABEL   2226
#define IDC_ADD_REPLACE         2227
#define IDC_ADD_COMMENT_LABEL   2228
#define IDC_ADD_COMMENT         2229

// Settings view controls
#define IDC_SET_HEADER          1401
#define IDC_SET_ASSOC           1402
#define IDC_SET_FONT_LABEL      1403
#define IDC_SET_FONT            1404
#define IDC_SET_ZOOM_LABEL      1405
#define IDC_SET_ZOOM            1406
#define IDC_SET_ZOOM_VALUE      1407
#define IDC_SET_LANG_LABEL      1408
#define IDC_SET_LANG            1409
#define IDC_SET_DEBUG           1410
#define IDC_SET_SAVE            1411
#define IDC_SET_FONTINFO        1412

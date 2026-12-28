/*
 * gcc simulator build only: the generated Makefile compiles the sources under
 * simulator/, but nothing outside the TouchGFX project, and the Notifications
 * screen needs the list's code. The MSVS project compiles
 * Libs/Source/Components/Settings/NotificationAppList.cpp directly and must
 * not list this file too, or its symbols are defined twice (LNK2005).
 */
#include "../../../Libs/Source/Components/Settings/NotificationAppList.cpp"

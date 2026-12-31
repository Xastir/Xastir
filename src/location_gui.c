/*
 *
 * XASTIR, Amateur Station Tracking and Information Reporting
 * Copyright (C) 1999,2000  Frank Giannandrea
 * Copyright (C) 2000-2026 The Xastir Group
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

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif  // HAVE_CONFIG_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <Xm/XmAll.h>

#include "xastir.h"
#include "main.h"
#include "globals.h"
#include "db_funcs.h"
#include "xa_config.h"
#include "util.h"
#include "mutex_utils.h"
#include "lang.h"
#include "snprintf.h"

// Must be last include file
#include "leak_detection.h"

extern XmFontList fontlist1;    // Menu/System fontlist

// Sizes for reading locations.sys, where each line is "name|lat long zoom".
// All include the terminating NUL.  The name is copied from the line buffer
// with memcpy(), so LOCATION_LINE_SIZE must not be less than
// LOCATION_NAME_SIZE.
#define LOCATION_LINE_SIZE 200
#define LOCATION_NAME_SIZE 100
#define LOCATION_POS_SIZE 100

// Size of each record in locations_db.dat.  sort_input_database() writes
// this many bytes from the buffer it is given and sort_list() reads the same
// number back, so the buffer, the writes and the reads must all use it.
#define LOCATION_RECORD_SIZE 200

Widget location_dialog = (Widget)NULL;
Widget location_list;

static xastir_mutex location_dialog_lock;





void location_gui_init(void)
{
  init_critical_section( &location_dialog_lock );
}





/************************************************/
/* button function for last location             */
/************************************************/
void Last_location(Widget UNUSED(w), XtPointer UNUSED(clientData), XtPointer UNUSED(callData) )
{
  map_pos_last_position();
}





/************************************************/
/* manage jump locations                        */
/************************************************/
void location_destroy_shell(Widget UNUSED(widget), XtPointer clientData, XtPointer UNUSED(callData) )
{
  Widget shell = (Widget) clientData;
  XtPopdown(shell);

  begin_critical_section(&location_dialog_lock, "location_gui.c:location_destroy_shell" );

  XtDestroyWidget(shell);
  location_dialog = (Widget)NULL;

  end_critical_section(&location_dialog_lock, "location_gui.c:location_destroy_shell" );

}





/************************************************/
/* jump to chosen location/zoom                 */
/************************************************/
void location_view(Widget UNUSED(w), XtPointer UNUSED(clientData), XtPointer UNUSED(callData) )
{
  int i,x;
  char *location;
  XmString *list;
  int found,done;
  FILE *f;
  char temp[LOCATION_LINE_SIZE];
  char name[LOCATION_NAME_SIZE];
  char pos[LOCATION_POS_SIZE];
  char *temp_ptr;
  char s_lat[20];
  char s_long[20];
  char s_sz[10];
  char location_file_path[MAX_VALUE];

  found=0;
  XtVaGetValues(location_list,XmNitemCount,&i,XmNitems,&list,NULL);

  x = xastir_selected_list_position(location_list);
  found = (x != 0);
  if (found)
  {
    location = xastir_xmstring_unparse(list[x - 1]);
    if (location == NULL)
    {
      return;
    }
  }
  get_user_base_dir("config/locations.sys", location_file_path,
                    sizeof(location_file_path));
  if (found)
  {
    f=fopen(location_file_path,"r");
    if (f!=NULL)
    {
      done=0;
      while (!feof(f) & !done)
      {
        (void)get_line(f,temp,sizeof(temp));
        if (!feof(f) && strlen(temp)>8)
        {
          temp_ptr=strtok(temp,"|");  /* get the name */
          if (temp_ptr!=NULL)
          {
            memcpy(name, temp, sizeof(name));
            name[sizeof(name)-1] = '\0';  // Terminate string
            temp_ptr=strtok(NULL,"|");  /* get the pos */
            xastir_snprintf(pos,
                            sizeof(pos),
                            "%s",
                            temp_ptr);
            if (strcmp(location,name)==0)
            {
              if (3 != sscanf(pos,"%19s %19s %9s", s_lat, s_long, s_sz))
              {
                fprintf(stderr,"location_view:sscanf parsing error\n");
                break;
              }
              map_pos(convert_lat_s2l(s_lat),convert_lon_s2l(s_long),atol(s_sz));
              done=1;
            }
          }
        }
      }
      (void)fclose(f);
    }
    else
    {
      fprintf(stderr,"Couldn't open file: %s\n", location_file_path );
    }
    XtFree(location);
  }
}





/************************************************/
/* sort and jump locations                      */
/************************************************/
void jump_sort(void)
{
  char temp[LOCATION_LINE_SIZE];
  char record[LOCATION_RECORD_SIZE];
  char *temp_ptr;
  FILE *f;
  char location_file_path[MAX_VALUE];
  char location_db_file_path[MAX_VALUE];

  get_user_base_dir("config/locations.sys", location_file_path,
                    sizeof(location_file_path));
  get_user_base_dir("data/locations_db.dat", location_db_file_path,
                    sizeof(location_db_file_path));
  f=fopen(location_file_path,"r");
  if (f!=NULL)
  {
    while (!feof(f))
    {
      (void)get_line(f,temp,sizeof(temp));
      if (!feof(f) && strlen(temp)>8)
      {
        temp_ptr=strtok(temp,"|");  /* get the name */
        if (temp_ptr!=NULL)
        {
          // Limit the name as location_view() and location_delete() do,
          // so that they can match it.
          memset(record, 0, sizeof(record));
          memcpy(record, temp, LOCATION_NAME_SIZE - 1);
          (void)sort_input_database(location_db_file_path,record,sizeof(record));
        }
      }
    }
    (void)fclose(f);
  }
  else
  {
    fprintf(stderr,"Couldn't open file: %s\n", location_file_path );
  }
}





/************************************************/
/* rebuild the sorted file and show it          */
/************************************************/
static void refresh_location_list(void)
{
  int n;
  char location_db_path[MAX_VALUE];

  get_user_base_dir("data/locations_db.dat", location_db_path,
                    sizeof(location_db_path));

  n=1;
  clear_sort_file(location_db_path);
  jump_sort();
  sort_list(location_db_path,LOCATION_RECORD_SIZE,location_list,&n);
}





/************************************************/
/* delete location/zoom                         */
/************************************************/
void location_delete(Widget UNUSED(w), XtPointer UNUSED(clientData), XtPointer UNUSED(callData) )
{
  int i,x;
  char *location;
  XmString *list;
  int found,ok;
  FILE *f,*fout;
  char temp[LOCATION_LINE_SIZE];
  char name[LOCATION_NAME_SIZE];
  char pos[LOCATION_POS_SIZE];
  char *temp_ptr;
  char filen[400];
  char filen_bak[400];
  char location_file_path[MAX_VALUE];
  char location_sys_path[MAX_VALUE];

  get_user_base_dir("config/locations.sys", location_file_path,
                    sizeof(location_file_path));
  get_user_base_dir("config/locations.sys-tmp", location_sys_path,
                    sizeof(location_sys_path));

  found=0;
  ok=0;
  XtVaGetValues(location_list,XmNitemCount,&i,XmNitems,&list,NULL);

  x = xastir_selected_list_position(location_list);
  found = (x != 0);
  if (found)
  {
    location = xastir_xmstring_unparse(list[x - 1]);
    if (location == NULL)
    {
      return;
    }
    XmListDeletePos(location_list, x);
  }
  if(found)
  {
    f=fopen(location_file_path,"r");
    if (f!=NULL)
    {
      fout=fopen(location_sys_path,"a");
      if (fout!=NULL)
      {
        while (!feof(f))
        {
          (void)get_line(f,temp,sizeof(temp));
          if (!feof(f) && strlen(temp)>8)
          {
            temp_ptr=strtok(temp,"|");  /* get the name */
            if (temp_ptr!=NULL)
            {
              memcpy(name, temp, sizeof(name));
              name[sizeof(name)-1] = '\0';  // Terminate string
              temp_ptr=strtok(NULL,"|");  /* get the pos */
              xastir_snprintf(pos,
                              sizeof(pos),
                              "%s",
                              temp_ptr);
              if (strcmp(location,name)!=0)
              {
                fprintf(fout,"%s|%s\n",name,pos);
              }
            }
          }
        }
        (void)fclose(fout);
        ok=1;
      }
      else
      {
        fprintf(stderr,"Couldn't open file: %s\n", location_sys_path );
      }

      (void)fclose(f);
    }
    else
    {
      fprintf(stderr,"Couldn't open file: %s\n", location_file_path );
    }
    XtFree(location);
  }

  if (ok==1)
  {

    xastir_snprintf(filen,
                    sizeof(filen),
                    "%s",
                    location_file_path);

    xastir_snprintf(filen_bak,
                    sizeof(filen_bak),
                    "%s",
                    location_sys_path);

    (void)unlink(filen);
    (void)rename(filen_bak,filen);
  }

}





/************************************************/
/* add location/zoom                            */
/************************************************/
void location_add(Widget UNUSED(w), XtPointer clientData, XtPointer UNUSED(callData) )
{
  char name[LOCATION_NAME_SIZE];
  char s_long[20];
  char s_lat[20];
  FILE *f, *fout;
  char temp[LOCATION_LINE_SIZE];
  char *temp_ptr;
  Widget my_text = (Widget) clientData;
  int len,found;
  char location_file_path[MAX_VALUE];

  get_user_base_dir("config/locations.sys", location_file_path,
                    sizeof(location_file_path));


  temp_ptr = XmTextFieldGetString(my_text);
  xastir_snprintf(name,
                  sizeof(name),
                  "%s",
                  temp_ptr);
  XtFree(temp_ptr);

  (void)remove_trailing_spaces(name);
  XmTextFieldSetString(my_text,"");
  /* should check for name used already */
  found=0;
  f=fopen(location_file_path,"r");
  if (f!=NULL)
  {
    while (!feof(f) && !found)
    {
      (void)get_line(f,temp,sizeof(temp));
      if (!feof(f) && strlen(temp)>8)
      {
        temp_ptr=strtok(temp,"|");  /* get the name */
        if (temp_ptr!=NULL)
        {
          if (strcmp(name,temp)==0)
          {
            found=1;
          }
        }
      }
    }
    (void)fclose(f);
  }
  else
  {
    fprintf(stderr,"Couldn't open file: %s\n", location_file_path );
  }

  if (!found)
  {
    /* delete entire list available */
    XmListDeleteAllItems(location_list);
    len = (int)strlen(name);
    if (len>0 && len<LOCATION_NAME_SIZE)
    {
      fout = fopen(location_file_path,"a");
      if (fout!=NULL)
      {
        convert_lat_l2s(center_latitude, s_lat, sizeof(s_lat), CONVERT_HP_NOSP);
        convert_lon_l2s(center_longitude, s_long, sizeof(s_long), CONVERT_HP_NOSP);
        fprintf(fout,"%s|%s %s %ld\n",name,s_lat,s_long,scale_y);
        (void)fclose(fout);
      }
      else
      {
        fprintf(stderr,"Couldn't open file: %s\n", location_file_path );
      }
    }
    else
    {
      popup_message_always(langcode("POPEM00022"),langcode("POPEM00023"));
    }

    /* resort the list and put it back up */
    refresh_location_list();
  }
  else
  {
    popup_message_always(langcode("POPEM00022"),langcode("POPEM00024"));  /* dupe name */
  }
}





/************************************************/
/* manage jump locations                        */
/************************************************/
void Jump_location(Widget UNUSED(w), XtPointer UNUSED(clientData), XtPointer UNUSED(callData) )
{
  static Widget  pane, scrollwindow, form, button_ok, button_add, button_delete, button_cancel, locdata, location_name;
  Arg al[50];           /* Arg List */
  unsigned int ac = 0;           /* Arg Count */
  Atom delw;

  if(!location_dialog)
  {

    begin_critical_section(&location_dialog_lock, "location_gui.c:Jump_location" );

    location_dialog = XtVaCreatePopupShell(langcode("JMLPO00001"),
                                           xmDialogShellWidgetClass,
                                           appshell,
                                           XmNdeleteResponse,XmDESTROY,
                                           XmNdefaultPosition, FALSE,
                                           XmNresize, FALSE,
                                           XmNfontList, fontlist1,
                                           NULL);

    pane = XtVaCreateWidget("Jump_location pane",
                            xmPanedWindowWidgetClass,
                            location_dialog,
                            MY_FOREGROUND_COLOR,
                            MY_BACKGROUND_COLOR,
                            NULL);

    scrollwindow = XtVaCreateManagedWidget("scrollwindow",
                                           xmScrolledWindowWidgetClass,
                                           pane,
                                           XmNscrollingPolicy, XmAUTOMATIC,
                                           NULL);

    form =  XtVaCreateWidget("Jump_location form",
                             xmFormWidgetClass,
                             scrollwindow,
                             XmNfractionBase, 5,
                             XmNautoUnmanage, FALSE,
                             XmNshadowThickness, 1,
                             MY_FOREGROUND_COLOR,
                             MY_BACKGROUND_COLOR,
                             NULL);

    /*set args for color */
    ac=0;
    XtSetArg(al[ac], XmNvisibleItemCount, 11);
    ac++;
    XtSetArg(al[ac], XmNtraversalOn, TRUE);
    ac++;
    XtSetArg(al[ac], XmNshadowThickness, 3);
    ac++;
    XtSetArg(al[ac], XmNbackground, colors[0x0ff]);
    ac++;
    XtSetArg(al[ac], XmNselectionPolicy, XmSINGLE_SELECT);
    ac++;
    XtSetArg(al[ac], XmNscrollBarPlacement, XmBOTTOM_RIGHT);
    ac++;
    XtSetArg(al[ac], XmNtopAttachment, XmATTACH_FORM);
    ac++;
    XtSetArg(al[ac], XmNtopOffset, 5);
    ac++;
    XtSetArg(al[ac], XmNbottomAttachment, XmATTACH_NONE);
    ac++;
    XtSetArg(al[ac], XmNrightAttachment, XmATTACH_FORM);
    ac++;
    XtSetArg(al[ac], XmNrightOffset, 5);
    ac++;
    XtSetArg(al[ac], XmNleftAttachment, XmATTACH_FORM);
    ac++;
    XtSetArg(al[ac], XmNleftOffset, 5);
    ac++;
    XtSetArg(al[ac], XmNforeground, MY_FG_COLOR);
    ac++;
    XtSetArg(al[ac], XmNbackground, MY_BG_COLOR);
    ac++;
    XtSetArg(al[ac], XmNfontList, fontlist1);
    ac++;

    location_list = XmCreateScrolledList(form,
                                         "Jump_location list",
                                         al,
                                         ac);

    refresh_location_list();

    locdata = XtVaCreateManagedWidget(langcode("JMLPO00003"),
                                      xmLabelWidgetClass,
                                      form,
                                      XmNtopAttachment, XmATTACH_WIDGET,
                                      XmNtopWidget, XtParent(location_list),
                                      XmNtopOffset, 10,
                                      XmNbottomAttachment, XmATTACH_NONE,
                                      XmNleftAttachment, XmATTACH_FORM,
                                      XmNleftOffset, 5,
                                      XmNrightAttachment, XmATTACH_NONE,
                                      MY_FOREGROUND_COLOR,
                                      MY_BACKGROUND_COLOR,
                                      XmNfontList, fontlist1,
                                      NULL);

    location_name = XtVaCreateManagedWidget("Jump_location Location_name",
                                            xmTextFieldWidgetClass,
                                            form,
                                            XmNeditable,   TRUE,
                                            XmNcursorPositionVisible, TRUE,
                                            XmNsensitive, TRUE,
                                            XmNshadowThickness,      1,
                                            XmNcolumns,21,
                                            XmNwidth,((21*7)+2),
                                            XmNbackground, colors[0x0f],
                                            XmNtopAttachment,XmATTACH_WIDGET,
                                            XmNtopWidget, XtParent(location_list),
                                            XmNtopOffset, 5,
                                            XmNbottomAttachment,XmATTACH_NONE,
                                            XmNleftAttachment, XmATTACH_WIDGET,
                                            XmNleftWidget,locdata,
                                            XmNrightAttachment,XmATTACH_FORM,
                                            XmNrightOffset, 5,
                                            XmNfontList, fontlist1,
                                            NULL);

    button_ok = XtVaCreateManagedWidget(langcode("JMLPO00002"),
                                        xmPushButtonGadgetClass,
                                        form,
                                        XmNtopAttachment, XmATTACH_WIDGET,
                                        XmNtopWidget, locdata,
                                        XmNtopOffset,15,
                                        XmNbottomAttachment, XmATTACH_FORM,
                                        XmNbottomOffset,5,
                                        XmNleftAttachment, XmATTACH_POSITION,
                                        XmNleftPosition, 0,
                                        XmNleftOffset, 3,
                                        XmNrightAttachment, XmATTACH_POSITION,
                                        XmNrightPosition, 1,
                                        XmNnavigationType, XmTAB_GROUP,
                                        XmNfontList, fontlist1,
                                        NULL);

    button_add = XtVaCreateManagedWidget(langcode("UNIOP00007"),
                                         xmPushButtonGadgetClass,
                                         form,
                                         XmNtopAttachment, XmATTACH_WIDGET,
                                         XmNtopWidget, locdata,
                                         XmNtopOffset,15,
                                         XmNbottomAttachment, XmATTACH_FORM,
                                         XmNbottomOffset,5,
                                         XmNleftAttachment, XmATTACH_POSITION,
                                         XmNleftPosition, 1,
                                         XmNrightAttachment, XmATTACH_POSITION,
                                         XmNrightPosition, 2,
                                         XmNnavigationType, XmTAB_GROUP,
                                         XmNfontList, fontlist1,
                                         NULL);

    button_delete = XtVaCreateManagedWidget(langcode("UNIOP00008"),
                                            xmPushButtonGadgetClass,
                                            form,
                                            XmNtopAttachment, XmATTACH_WIDGET,
                                            XmNtopWidget, locdata,
                                            XmNtopOffset,15,
                                            XmNbottomAttachment, XmATTACH_FORM,
                                            XmNbottomOffset,5,
                                            XmNleftAttachment, XmATTACH_POSITION,
                                            XmNleftPosition, 2,
                                            XmNrightAttachment, XmATTACH_POSITION,
                                            XmNrightPosition, 3,
                                            XmNnavigationType, XmTAB_GROUP,
                                            XmNfontList, fontlist1,
                                            NULL);

    button_cancel = XtVaCreateManagedWidget(langcode("UNIOP00003"),
                                            xmPushButtonGadgetClass,
                                            form,
                                            XmNtopAttachment, XmATTACH_WIDGET,
                                            XmNtopWidget, locdata,
                                            XmNtopOffset,15,
                                            XmNbottomAttachment, XmATTACH_FORM,
                                            XmNbottomOffset,5,
                                            XmNleftAttachment, XmATTACH_POSITION,
                                            XmNleftPosition, 4,
                                            XmNrightAttachment, XmATTACH_POSITION,
                                            XmNrightPosition, 5,
                                            XmNrightOffset, 3,
                                            XmNnavigationType, XmTAB_GROUP,
                                            XmNfontList, fontlist1,
                                            NULL);

    XtAddCallback(button_cancel, XmNactivateCallback, location_destroy_shell, location_dialog);
    XtAddCallback(button_ok, XmNactivateCallback, location_view, NULL);
    XtAddCallback(button_add, XmNactivateCallback, location_add, location_name);
    XtAddCallback(button_delete, XmNactivateCallback, location_delete, NULL);

    pos_dialog(location_dialog);

    delw = XInternAtom(XtDisplay(location_dialog),"WM_DELETE_WINDOW", FALSE);
    XmAddWMProtocolCallback(location_dialog, delw, location_destroy_shell, (XtPointer)location_dialog);

    XtManageChild(form);
    XtManageChild(location_list);
    XtVaSetValues(location_list, XmNbackground, colors[0x0f], NULL);
    XtManageChild(pane);

    resize_dialog(form, location_dialog);

    end_critical_section(&location_dialog_lock, "location_gui.c:location_destroy_shell" );

    XtPopup(location_dialog,XtGrabNone);

    // Move focus to the Close button.  This appears to highlight the
    // button fine, but we're not able to hit the <Enter> key to
    // have that default function happen.  Note:  We _can_ hit the
    // <SPACE> key, and that activates the option.
//        XmUpdateDisplay(location_dialog);
    XmProcessTraversal(button_cancel, XmTRAVERSE_CURRENT);

  }
  else
  {
    XtPopup(location_dialog,XtGrabNone);
    (void)XRaiseWindow(XtDisplay(location_dialog), XtWindow(location_dialog));
  }
}



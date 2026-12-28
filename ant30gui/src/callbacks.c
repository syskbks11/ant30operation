#ifdef HAVE_CONFIG_H
#  include <config.h>
#endif

#include <gtk/gtk.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#include "libtkb.h"
#include "callbacks.h"
#include "interface.h"
#include "support.h"

#include "callbacks.h"
#include "interface.h"
#include "support.h"
#include "callbacksSub.h"
#include "tkb32clGUIParam.h"
#include "import/tkb32clFunc.h"
const char dir[] = "../etc";

static int _setParameterCore(const tParamGUI* p, const char* grpName, const char* obsrName, const char* obsFile, char* msg);
static int _sourceTrackingCore(const char* obsFlag, const char* raH, const char* raM, const char* raS, const char* decH, const char* decM, const char* decS, char* msg);//090803 in


void
on_btnSetParameter_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  const gchar* grpName;
  const gchar* obsrName;
  const gchar* obsFile;
  char tmp[2048];
  char msg[1024];
  int i;
  int ret;

	ret = _setParameterCore(p, gtk_entry_get_text(GTK_ENTRY(p->entGroupName)), gtk_entry_get_text(GTK_ENTRY(p->entProjectName)), gtk_entry_get_text(GTK_ENTRY(p->entObsFileName)), tmp);//090803 in
	if(ret){
		dialog_ok(tmp);
		if(ret != 8){
			return;
		}
	}
/* 090803 out
  confInit();
  sprintf(tmp, "%s/tkb32cl.conf", dir);
  if(confAddFile(tmp)){
    /* throw "";
  }
  for(i = 1; i < p->argc; i++){
    if(confAddFile(p->argv[i])){
      /* throw "";
    }
  }
  grpName = gtk_entry_get_text(GTK_ENTRY(p->entGroupName));
  obsrName = gtk_entry_get_text(GTK_ENTRY(p->entProjectName));
  obsFile = gtk_entry_get_text(GTK_ENTRY(p->entObsFileName));
  if(grpName[0] == '\0'){
    dialog_ok("Please input Group Name.");
    return;
  }
  if(obsrName[0] == '\0'){
    dialog_ok("Please input Project Name.");
    return;
  }
  if(obsFile[0] == '\0'){
    dialog_ok("Please input obsFile Name.");
    return;
  }

  //sprintf(tmp, "%s/%s.obs", dir, obsFile);
  sprintf(tmp, "%s/%s/%s/%s.obs", dir, grpName, obsrName, obsFile);
  if(confAddFile(tmp)){
    sprintf(msg, "Not found obsTable(%s)", tmp);
    dialog_ok(msg);
    return;
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("DeviceTable"));
  if(confAddFile(tmp)){
    printf("init Not found DeviceTable(%s)", tmp);
    dialog_ok("Device table not found.");
    return;
    /* throw "";
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("SourceTable"));
  if(confAddFile(tmp)){
    printf("init Not found SourceTable(%s)", tmp);
    dialog_ok("Source table not found.");
    return;
    /* throw "";
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("ScanTable"));
  if(confAddFile(tmp)){
    printf("init Not found ScanTable(%s)", tmp);
    dialog_ok("Scan table not found.");
    return;
    /* throw "";
  }
  //! obsTable名を追加
  sprintf(tmp, "ObsTable %s.obs", obsFile);
  confAddStr(tmp);

  //! パラメータを表示＆記録
  printf("Initialize Parameters.");
  confPrint();

  ret = tkb32clFuncReqInit();
  if(ret){
    dialog_ok("Reject init");
  }
*/
  callbacksSubViewParam(p);
}

static int _setParameterCore(const tParamGUI* p, const char* grpName, const char* obsrName, const char* obsFile, char* msg){
  char tmp[1024];
//  char msg[1024];
  int i;
  int ret;

  confInit();
  sprintf(tmp, "%s/tkb32cl.conf", dir);
  if(confAddFile(tmp)){
    /* throw "";*/
  }
/*
  for(i = 1; i < p->argc; i++){
    if(confAddFile(p->argv[i])){
      /* throw "";
    }
  }
*/
/*
  grpName = gtk_entry_get_text(GTK_ENTRY(p->entGroupName));
  obsrName = gtk_entry_get_text(GTK_ENTRY(p->entProjectName));
  obsFile = gtk_entry_get_text(GTK_ENTRY(p->entObsFileName));
*/
  if(grpName[0] == '\0'){
	sprintf(msg, "Please input Group Name.");
//    dialog_ok("Please input Group Name.");
    return 1;
  }
  if(obsrName[0] == '\0'){
	sprintf(msg, "Please input Project Name.");
//    dialog_ok("Please input Project Name.");
    return 2;
  }
  if(obsFile[0] == '\0'){
	sprintf(msg, "Please input obsFile Name.");
//    dialog_ok("Please input obsFile Name.");
    return 3;
  }

  //sprintf(tmp, "%s/%s.obs", dir, obsFile);
  sprintf(tmp, "%s/%s/%s/%s.obs", dir, grpName, obsrName, obsFile);
  if(confAddFile(tmp)){
    sprintf(msg, "Not found obsTable(%s)", tmp);
//    dialog_ok(msg);
    return 4;
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("DeviceTable"));
  if(confAddFile(tmp)){
	sprintf(msg, "Device table (%s) not found.", tmp);
//    printf("init Not found DeviceTable(%s)", tmp);
//    dialog_ok("Device table not found.");
    return 5;
    /* throw "";*/
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("SourceTable"));
  if(confAddFile(tmp)){
	sprintf(msg, "Source table (%s) not found.", tmp);
//    printf("init Not found SourceTable(%s)", tmp);
//    dialog_ok("Source table not found.");
    return 6;
    /* throw "";*/
  }
  sprintf(tmp, "%s/%s/%s/%s", dir, grpName, obsrName, confGetStr("ScanTable"));
  if(confAddFile(tmp)){
	sprintf(msg, "Scan table (%s) not found.", tmp);
//    printf("init Not found ScanTable(%s)", tmp);
//    dialog_ok("Scan table not found.");
    return 7;
    /* throw "";*/
  }
  //! obsTable名を追加
  sprintf(tmp, "ObsTable %s.obs", obsFile);
  confAddStr(tmp);

  g_snprintf(tmp, sizeof(tmp), "%s %s", LO1_FREQUENCY_MODE_KEY, lo1FrequencyModeName(p->lo1Mode));
  confAddStr(tmp);
  if(p->lo1Mode != LO1_DEVICE){
    const double ghz = p->lo1Mode == LO1_FIXED ? p->fixedSgGHz : p->manualLo1GHz;
    gchar value[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_dtostr(value, sizeof(value), ghz);
    g_snprintf(tmp, sizeof(tmp), "%s %s", MANUAL_LO1_FREQUENCY_KEY, value);
    confAddStr(tmp);
  }

  //! パラメータを表示＆記録
  printf("Initialize Parameters.");
  confPrint();

  ret = tkb32clFuncReqInit();
  if(ret){
	sprintf(msg, "Reject init");
//    dialog_ok("Reject init");
	return 8;
  }
//  callbacksSubViewParam(p);
	return 0;//normal end
}

void
on_btnStartObs_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  callbacksSubDrawMap(NULL);
  ret = tkb32clFuncReqStartObs();
  if(ret){
    dialog_ok("Reject startObs");
  }
}


void
on_btnStopObs_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = tkb32clFuncReqStopObs();
  if(ret){
    dialog_ok("Reject stopObs");
  }
}

void
on_btnEnd_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = tkb32clFuncReqEnd();
  if(ret){
    dialog_ok("Reject end");
  }
}

void
on_btnViewParameter_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  gtk_widget_show (p->winParameterList);
}

void
on_btnViewAllStatus_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  gtk_widget_show(p->winAllStatus);
}

void
on_btnChopperOpen_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqRopen();
  }
}


void
on_btnChopperClose_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqRclose();
  }
}


void
on_btnChopperOrigin_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqRorigine();
  }
}


static const double CELSIUS_OFFSET = 273.15;

static void manual_input_toggled(GtkToggleButton* toggle, gpointer input)
{
  gtk_widget_set_sensitive(GTK_WIDGET(input), gtk_toggle_button_get_active(toggle));
}

static gboolean read_number(GtkWidget* entry, double* value)
{
  const gchar* text = gtk_entry_get_text(GTK_ENTRY(entry));
  gchar* end;
  *value = g_ascii_strtod(text, &end);
  if(end == text || !isfinite(*value)){
    return FALSE;
  }
  while(g_ascii_isspace(*end)){
    ++end;
  }
  return *end == '\0';
}

static void set_entry_number(GtkWidget* entry, double value)
{
  gchar text[G_ASCII_DTOSTR_BUF_SIZE];
  gtk_entry_set_text(GTK_ENTRY(entry), g_ascii_formatd(text, sizeof(text), "%.12g", value));
}

static const gchar* load_temperature_source(int source)
{
  switch(source){
    case LOAD_TEMPERATURE_SOURCE_MANUAL: return _("Manual");
    case LOAD_TEMPERATURE_SOURCE_MEASURED: return _("Measured");
    case LOAD_TEMPERATURE_SOURCE_DEFAULT: return _("Default");
    case LOAD_TEMPERATURE_SOURCE_WEATHER: return _("Weather + offset");
    case LOAD_TEMPERATURE_SOURCE_WEATHER_HELD: return _("Held");
    default: return _("Unavailable");
  }
}

static void settings_value_label(GtkWidget* table, int column, int row, gboolean available, double value)
{
  gchar text[48] = "—";
  if(available){
    g_snprintf(text, sizeof(text), "%.2f", value);
  }
  gtk_table_attach_defaults(GTK_TABLE(table), gtk_label_new(text), column, column + 1, row, row + 1);
}

static void disable_other_temperature_mode(GtkToggleButton* toggle, gpointer other)
{
  if(gtk_toggle_button_get_active(toggle)){
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(other), FALSE);
  }
}

void
on_btnLoadTemperature_clicked(GtkButton* button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  static const gchar* const names[LOAD_TEMPERATURE_COUNT] = {
    "Load temperature [°C]", "Box temperature [°C]"
  };

  if(tkb32clFuncReqStatus()){
    dialog_ok(_("Could not read the load temperature settings from ant30."));
    return;
  }
  const LoadTemperaturesStatus* remote = tkb32clFuncGetLoadTemperatures();
  if(!remote || remote->mode != LOAD_TEMPERATURE_INDEPENDENT){
    dialog_ok(_("Update ant30 to set the load and box temperatures independently."));
    return;
  }
  const LoadTemperaturesStatus status = *remote;
  const LoadWeatherTracking* tracking = tkb32clFuncGetLoadWeatherTracking();
  const gboolean supports_tracking = tracking != NULL;
  const LoadWeatherTracking initial_tracking = tracking ? *tracking : (LoadWeatherTracking){0};
  const double weather_kelvin = tkb32clFuncGetAnsData()->weathData[WEATHER_AIR_TEMPERATURE];
  const WeatherOverridesStatus* weather = tkb32clFuncGetWeatherOverrides();
  const int air_source = weather ? weather->source[WEATHER_AIR_TEMPERATURE] : WEATHER_SOURCE_NONE;
  const gboolean has_weather = weather_kelvin > 0.0 && isfinite(weather_kelvin) &&
    (air_source == WEATHER_SOURCE_MEASURED || air_source == WEATHER_SOURCE_MANUAL);

  GtkWidget* dialog = gtk_dialog_new_with_buttons(_("Load temperatures"), GTK_WINDOW(p->winTkb32clGUI),
                                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                   GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                                   _("Submit"), GTK_RESPONSE_ACCEPT, NULL);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
  GtkWidget* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
  gtk_container_set_border_width(GTK_CONTAINER(content), 10);
  gtk_box_set_spacing(GTK_BOX(content), 6);

  GtkWidget* fields = gtk_table_new(LOAD_TEMPERATURE_COUNT + 1, 6, FALSE);
  GtkWidget* entries[LOAD_TEMPERATURE_COUNT];
  GtkWidget* manual[LOAD_TEMPERATURE_COUNT];
  gtk_table_set_col_spacings(GTK_TABLE(fields), 8);
  gtk_table_set_row_spacings(GTK_TABLE(fields), 4);
  gtk_box_pack_start(GTK_BOX(content), fields, FALSE, FALSE, 0);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("In use")), 1, 2, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Default")), 2, 3, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Measured")), 3, 4, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Manual override")), 4, 5, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Manual value")), 5, 6, 0, 1);

  for(int i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
    const int row = i + 1;
    GtkWidget* label = gtk_label_new(_(names[i]));
    gtk_misc_set_alignment(GTK_MISC(label), 0, 0.5);
    gtk_table_attach_defaults(GTK_TABLE(fields), label, 0, 1, row, row + 1);

    gchar active[96];
    const gchar* source = load_temperature_source(status.source[i]);
    if(status.effective.kelvin[i] > 0.0){
      g_snprintf(active, sizeof(active), "%.2f (%s)", status.effective.kelvin[i] - CELSIUS_OFFSET, source);
    }
    else{
      g_strlcpy(active, source, sizeof(active));
    }
    gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(active), 1, 2, row, row + 1);
    settings_value_label(fields, 2, row, status.defaults.kelvin[i] > 0.0,
                         status.defaults.kelvin[i] - CELSIUS_OFFSET);
    settings_value_label(fields, 3, row, status.measured.kelvin[i] > 0.0,
                         status.measured.kelvin[i] - CELSIUS_OFFSET);

    entries[i] = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entries[i]), 12);
    gtk_entry_set_activates_default(GTK_ENTRY(entries[i]), TRUE);
    const double initial = status.manual.kelvin[i] > 0.0 ? status.manual.kelvin[i] :
                           status.defaults.kelvin[i] > 0.0 ? status.defaults.kelvin[i] :
                           status.measured.kelvin[i];
    if(initial > 0.0){
      set_entry_number(entries[i], initial - CELSIUS_OFFSET);
    }
    manual[i] = gtk_check_button_new();
    gtk_widget_set_tooltip_text(manual[i], _(names[i]));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(manual[i]), (status.manualMask & (1 << i)) != 0);
    gtk_table_attach(GTK_TABLE(fields), manual[i], 4, 5, row, row + 1, 0, 0, 0, 0);
    gtk_table_attach_defaults(GTK_TABLE(fields), entries[i], 5, 6, row, row + 1);
    g_signal_connect(manual[i], "toggled", G_CALLBACK(manual_input_toggled), entries[i]);
    manual_input_toggled(GTK_TOGGLE_BUTTON(manual[i]), entries[i]);
  }

  GtkWidget* weather_row = gtk_hbox_new(FALSE, 8);
  gtk_box_pack_start(GTK_BOX(content), weather_row, FALSE, FALSE, 0);

  GtkWidget* follow_weather = gtk_check_button_new_with_label(_("Track weather for load"));
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(follow_weather), initial_tracking.enabled);
  gtk_widget_set_sensitive(follow_weather, supports_tracking);
  if(!supports_tracking){
    gtk_widget_set_tooltip_text(follow_weather, _("Update ant30 to enable weather tracking."));
  }
  gtk_box_pack_start(GTK_BOX(weather_row), follow_weather, FALSE, FALSE, 0);

  gchar weather_text[96];
  if(has_weather){
    g_snprintf(weather_text, sizeof(weather_text), _("Weather temperature %.2f °C"),
               weather_kelvin - CELSIUS_OFFSET);
  }
  else{
    g_strlcpy(weather_text, _("Weather temperature unavailable"), sizeof(weather_text));
  }
  gtk_box_pack_start(GTK_BOX(weather_row), gtk_label_new(weather_text), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(weather_row), gtk_label_new(_("Offset [°C]")), FALSE, FALSE, 0);
  GtkWidget* weather_offset = gtk_entry_new();
  gtk_entry_set_width_chars(GTK_ENTRY(weather_offset), 8);
  gtk_entry_set_activates_default(GTK_ENTRY(weather_offset), TRUE);
  set_entry_number(weather_offset, initial_tracking.offsetC);
  gtk_box_pack_start(GTK_BOX(weather_row), weather_offset, FALSE, FALSE, 0);
  g_signal_connect(follow_weather, "toggled", G_CALLBACK(manual_input_toggled), weather_offset);
  g_signal_connect(follow_weather, "toggled", G_CALLBACK(disable_other_temperature_mode),
                   manual[LOAD_TEMPERATURE_LOAD]);
  g_signal_connect(manual[LOAD_TEMPERATURE_LOAD], "toggled", G_CALLBACK(disable_other_temperature_mode),
                   follow_weather);
  manual_input_toggled(GTK_TOGGLE_BUTTON(follow_weather), weather_offset);

  GtkWidget* message = gtk_label_new("");
  gtk_box_pack_start(GTK_BOX(content), message, FALSE, FALSE, 0);
  gtk_widget_show_all(dialog);
  while(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT){
    LoadTemperaturesRequest request = {0};
    request.mode = LOAD_TEMPERATURE_INDEPENDENT;
    int i;
    for(i = 0; i < LOAD_TEMPERATURE_COUNT; ++i){
      if(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(manual[i]))){
        continue;
      }
      double celsius;
      if(!read_number(entries[i], &celsius) || celsius <= -CELSIUS_OFFSET){
        gtk_label_set_text(GTK_LABEL(message), _("Enter a temperature above -273.15 °C for each checked row."));
        gtk_widget_grab_focus(entries[i]);
        break;
      }
      request.manual.kelvin[i] = celsius + CELSIUS_OFFSET;
      request.manualMask |= 1 << i;
    }
    if(i != LOAD_TEMPERATURE_COUNT){
      continue;
    }
    LoadWeatherTrackingRequest settings = {request, initial_tracking};
    settings.tracking.enabled = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(follow_weather));
    if(settings.tracking.enabled && !read_number(weather_offset, &settings.tracking.offsetC)){
      gtk_label_set_text(GTK_LABEL(message), _("Enter a valid weather offset."));
      gtk_widget_grab_focus(weather_offset);
      continue;
    }
    const int result = supports_tracking ? tkb32clFuncSetLoadWeatherTracking(&settings) :
                                         tkb32clFuncSetLoadTemperatures(&request);
    if(result == 0){
      break;
    }
    gtk_label_set_text(GTK_LABEL(message), result < 0
        ? _("Could not confirm the setting with ant30.")
        : _("ant30 rejected the temperature settings."));
  }
  gtk_widget_destroy(dialog);
}

static const gchar* weather_source(int source)
{
  switch(source){
    case WEATHER_SOURCE_MANUAL: return _("Manual");
    case WEATHER_SOURCE_MEASURED: return _("Measured");
    case WEATHER_SOURCE_DEFAULT: return _("Default");
    case WEATHER_SOURCE_HELD: return _("Held");
    default: return _("Unavailable");
  }
}

void
on_btnWeather_clicked(GtkButton* button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  static const gchar* const fieldNames[WEATHER_FIELD_COUNT] = {
    "Air temperature [°C]", "Atmospheric pressure [hPa]", "Water vapor pressure [hPa]",
    "Wind direction [deg]", "Average wind speed [m/s]", "Maximum wind speed [m/s]"
  };

  if(tkb32clFuncReqStatus()){
    dialog_ok(_("Could not read the weather settings from ant30."));
    return;
  }
  const WeatherSettingsStatus* status = tkb32clFuncGetWeatherSettings();
  const WeatherOverridesStatus* overrides = tkb32clFuncGetWeatherOverrides();
  if(!status || !overrides){
    dialog_ok(_("Update ant30 to set weather fields independently."));
    return;
  }
  const WeatherValues* defaults = tkb32clFuncGetWeatherDefaults();
  const double* effective = tkb32clFuncGetAnsData()->weathData;
  const gboolean hasMeasured = status->measured.values[WEATHER_AIR_TEMPERATURE] > 0.0;
  const gboolean hasDefaults = defaults && defaults->values[WEATHER_AIR_TEMPERATURE] > 0.0;

  GtkWidget* dialog = gtk_dialog_new_with_buttons(_("Weather"), GTK_WINDOW(p->winTkb32clGUI),
                                                 GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                                 _("Submit"), GTK_RESPONSE_ACCEPT, NULL);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
  GtkWidget* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
  gtk_container_set_border_width(GTK_CONTAINER(content), 10);
  gtk_box_set_spacing(GTK_BOX(content), 6);

  GtkWidget* fields = gtk_table_new(WEATHER_FIELD_COUNT + 1, 6, FALSE);
  GtkWidget* entries[WEATHER_FIELD_COUNT];
  GtkWidget* manual[WEATHER_FIELD_COUNT];
  gtk_table_set_col_spacings(GTK_TABLE(fields), 8);
  gtk_table_set_row_spacings(GTK_TABLE(fields), 4);
  gtk_box_pack_start(GTK_BOX(content), fields, FALSE, FALSE, 0);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("In use")), 1, 2, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Default")), 2, 3, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Measured")), 3, 4, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Manual override")), 4, 5, 0, 1);
  gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(_("Manual value")), 5, 6, 0, 1);

  for(int i = 0; i < WEATHER_FIELD_COUNT; ++i){
    const int row = i + 1;
    const int bit = 1 << i;
    const double offset = i == WEATHER_AIR_TEMPERATURE ? CELSIUS_OFFSET : 0.0;
    GtkWidget* label = gtk_label_new(_(fieldNames[i]));
    gtk_misc_set_alignment(GTK_MISC(label), 0, 0.5);
    gtk_table_attach_defaults(GTK_TABLE(fields), label, 0, 1, row, row + 1);

    gchar active[96];
    const int source = overrides->source[i];
    if(source == WEATHER_SOURCE_NONE){
      g_strlcpy(active, weather_source(source), sizeof(active));
    }
    else{
      g_snprintf(active, sizeof(active), "%.2f (%s)", effective[i] - offset, weather_source(source));
    }
    gtk_table_attach_defaults(GTK_TABLE(fields), gtk_label_new(active), 1, 2, row, row + 1);
    settings_value_label(fields, 2, row, hasDefaults, hasDefaults ? defaults->values[i] - offset : 0.0);
    settings_value_label(fields, 3, row, hasMeasured, status->measured.values[i] - offset);

    entries[i] = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entries[i]), 12);
    gtk_entry_set_activates_default(GTK_ENTRY(entries[i]), TRUE);
    const WeatherValues* initial = overrides->storedManualMask & bit ? &status->manual :
                                   hasDefaults ? defaults : hasMeasured ? &status->measured : NULL;
    if(initial){
      set_entry_number(entries[i], initial->values[i] - offset);
    }
    if(i == WEATHER_WIND_DIRECTION){
      gtk_widget_set_tooltip_text(entries[i], _("0 = calm, 360 = north"));
    }

    manual[i] = gtk_check_button_new();
    gtk_widget_set_tooltip_text(manual[i], _(fieldNames[i]));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(manual[i]), (overrides->manualMask & bit) != 0);
    gtk_table_attach(GTK_TABLE(fields), manual[i], 4, 5, row, row + 1, 0, 0, 0, 0);
    gtk_table_attach_defaults(GTK_TABLE(fields), entries[i], 5, 6, row, row + 1);
    g_signal_connect(manual[i], "toggled", G_CALLBACK(manual_input_toggled), entries[i]);
    manual_input_toggled(GTK_TOGGLE_BUTTON(manual[i]), entries[i]);
  }

  GtkWidget* message = gtk_label_new("");
  gtk_label_set_line_wrap(GTK_LABEL(message), TRUE);
  gtk_box_pack_start(GTK_BOX(content), message, FALSE, FALSE, 0);
  gtk_widget_show_all(dialog);
  while(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT){
    WeatherSettingsRequest request = {0};
    request.mode = WEATHER_INDEPENDENT;
    int i;
    for(i = 0; i < WEATHER_FIELD_COUNT; ++i){
      if(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(manual[i]))){
        continue;
      }
      if(!read_number(entries[i], &request.manual.values[i])){
        gchar error[96];
        g_snprintf(error, sizeof(error), _("Enter a number for %s."), _(fieldNames[i]));
        gtk_label_set_text(GTK_LABEL(message), error);
        gtk_widget_grab_focus(entries[i]);
        break;
      }
      if(i == WEATHER_AIR_TEMPERATURE){
        request.manual.values[i] += CELSIUS_OFFSET;
      }
      request.manualMask |= 1 << i;
    }
    if(i != WEATHER_FIELD_COUNT){
      continue;
    }

    const int result = tkb32clFuncSetWeather(&request);
    if(result == 0){
      break;
    }
    gtk_label_set_text(GTK_LABEL(message), result < 0
        ? _("Could not confirm the setting with ant30.")
        : _("ant30 rejected the weather values. Check the selected fields and their units."));
  }
  gtk_widget_destroy(dialog);
}

void
on_btn2ndIFGHz_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  const gchar* tmp;
  double freq;
  int ret;

  tmp = gtk_entry_get_text(GTK_ENTRY(p->ent2ndIFGHz));
  if(tmp[0] == '\0'){
    return;
  }
  freq = atof(tmp);
  
  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSetLo2Freq(freq);
  }
}


void
on_btn2ndIFdBm_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  const gchar* tmp;
  double amp;
  int ret;

  tmp = gtk_entry_get_text(GTK_ENTRY(p->ent2ndIFdBm));
  if(tmp[0] == '\0'){
    return;
  }
  amp = atof(tmp);

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSetLo2Amp(amp);
  }
}


void
on_btnSASec_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  const gchar* tmp;
  double t;
  int ret;

  tmp = gtk_entry_get_text(GTK_ENTRY(p->entSASec));
  if(tmp[0] == '\0'){
    return;
  }
  t = atof(tmp);

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSetSaIntegTime(t);
  }
}


void
on_btnSAStartR_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSaStart(2);//2:R
  }
}

void
on_btnSAStartOn_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSaStart(0);//0:On
  }
}

void
on_btnSAStartOff_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSaStart(1);//1:Off
  }
}

void
on_btnACUPosOff_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  //tParamGUI* p = callbacksSubGetInstance();
  const gchar* az;
  const gchar* el;
  double posoff[2];

  az = gtk_entry_get_text(GTK_ENTRY(p->entObsPosOffAZ));
  el = gtk_entry_get_text(GTK_ENTRY(p->entObsPosOffEL));

  if(az[0] == '\0' || el[0] == '\0'){
    return;
  }
  posoff[0] = atof(az);
  posoff[1] = atof(el);
  p->posoff0 = posoff[0];
  p->posoff1 = posoff[1];

  tkb32clFuncReqPosoff(posoff);
}


void
on_btnACUAZEL_clicked (GtkButton * button, gpointer user_data)
{
  
}


/*!
\breif SourceTracking指令を出力する
*/
void
on_btnObsSrc_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  const gchar* obsFlag;
  const gchar* raH;
  const gchar* raM;
  const gchar* raS;
  const gchar* decH;
  const gchar* decM;
  const gchar* decS;


  int ret;
  char tmp[256];

	ret = _sourceTrackingCore(gtk_entry_get_text(GTK_ENTRY(GTK_COMBO (p->cmbObsFlag)->entry)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsXDeg)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsXMin)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsXSec)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsYDeg)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsYMin)), 
		gtk_entry_get_text(GTK_ENTRY(p->entObsYSec)), tmp);//090803 in
	if(ret){//090803 in
		dialog_ok(tmp);
		if(ret != 3){
			return;
		}
	}

/* 090803 moved to _sourceTrackingCore()
  int d1, m1, d2, m2;
  double s1, s2;
  int i;
  int SourceFlag = 0;
  int Coordinate = 0;
  int Epoch = 0;
  char SourceName[256] = {'\0'};

  char* srctrk[] = {
    "ObsTable srctrk.obs",
    "SourceName	srctrk",
    "ScanFlag	1001",          //!< 1001:SourceTracking
    //"SourceFlag	0",         //!< 0:太陽系外 1~12:太陽系惑星 99:Commet
    //"Coordinate	1",         //!< 1:RADEC 2:LB 3:AZEL
    //"Epoch	2",             //!< 1:B1950 2:J2000
    NULL
  };

  confInit();
  sprintf(tmp, "%s/tkb32cl.conf", dir);
  if(confAddFile(tmp)){
    /* throw "";
  }
  //! ダミーのパラメータを登録
  for(i = 0; srctrk[i] != NULL; i++){
    confAddStr(srctrk[i]);
  }

  //! 天体フラグ取得
  obsFlag = gtk_entry_get_text(GTK_ENTRY(GTK_COMBO (p->cmbObsFlag)->entry));
  if(obsFlag[0] == '\0'){
    dialog_ok("Please input Flag");
    return;
  }
  else if(0 == strcmp(obsFlag, "RADEC (B1950)")){
    SourceFlag = 0;
    Coordinate = 1;
    Epoch = 1;
  }
  else if(0 == strcmp(obsFlag, "RADEC (J2000)")){
    SourceFlag = 0;
    Coordinate = 1;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "LB (B1950)")){
    SourceFlag = 0;
    Coordinate = 2;
    Epoch = 1;
  }
  else if(0 == strcmp(obsFlag, "LB (J2000)")){
    SourceFlag = 0;
    Coordinate = 2;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "AZEL")){
    SourceFlag = 99;
    Coordinate = 3;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "Mercury")){
    SourceFlag = 1;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Venus")){
    SourceFlag = 2;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Mars")){
    SourceFlag = 4;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Jupiter")){
    SourceFlag = 5;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Saturn")){
    SourceFlag = 6;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Uranus")){
    SourceFlag = 7;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Neptune")){
    SourceFlag = 8;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Pluto")){
    SourceFlag = 9;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Moon")){
    SourceFlag = 10;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Sun")){
    SourceFlag = 11;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  sprintf(tmp, "SourceName %s", SourceName);
  confAddStr(tmp);
  sprintf(tmp, "SourceFlag %d", SourceFlag);
  confAddStr(tmp);
  sprintf(tmp, "Coordinate %d", Coordinate);
  confAddStr(tmp);
  sprintf(tmp, "Epoch %d", Epoch);
  confAddStr(tmp);

  //! 座標取得
  d1 = m1 = s1 = 0;
  d2 = m2 = s2 = 0;
  if(SourceFlag == 0 || SourceFlag == 99){
    raH = gtk_entry_get_text(GTK_ENTRY(p->entObsXDeg));
    raM = gtk_entry_get_text(GTK_ENTRY(p->entObsXMin));
    raS = gtk_entry_get_text(GTK_ENTRY(p->entObsXSec));
    decH = gtk_entry_get_text(GTK_ENTRY(p->entObsYDeg));
    decM = gtk_entry_get_text(GTK_ENTRY(p->entObsYMin));
    decS = gtk_entry_get_text(GTK_ENTRY(p->entObsYSec));
    if(raH[0] == '\0' || raM[0] == '\0' || raS[0] == '\0'
      || decH[0] == '\0' || decM[0] == '\0' || decS[0] == '\0'){
        dialog_ok("Please input source X Y");
        return;
    }
    d1 = atoi(raH);
    m1 = atoi(raM);
    s1 = atof(raS);
    d2 = atoi(decH);
    m2 = atoi(decM);
    s2 = atof(decS);
  }
  sprintf(tmp, "X_HorD %d", d1);
  confAddStr(tmp);
  sprintf(tmp, "X_Min %d", m1);
  confAddStr(tmp);
  sprintf(tmp, "X_Sec %lf", s1);
  confAddStr(tmp);
  sprintf(tmp, "Y_Deg %d", d2);
  confAddStr(tmp);
  sprintf(tmp, "Y_Min %d", m2);
  confAddStr(tmp);
  sprintf(tmp, "Y_Sec %lf", s2);
  confAddStr(tmp);

  //! パラメータを表示＆記録
  confPrint();

  ret = tkb32clFuncReqInit();
  if(ret){
    dialog_ok("Reject Source Tracking");
  }
*/
  callbacksSubViewParam(p);
}


int _sourceTrackingCore(const char* obsFlag, const char* raH, const char* raM, const char* raS, const char* decH, const char* decM, const char* decS, char* msg){
  int d1, m1, d2, m2;
  double s1, s2;
  int i;
  int ret;
  char tmp[256];
  int SourceFlag = 0;
  int Coordinate = 0;
  int Epoch = 0;
  char SourceName[256] = {'\0'};

  char* srctrk[] = {
    "ObsTable srctrk.obs",
    "SourceName	srctrk",
    "ScanFlag	1001",          //!< 1001:SourceTracking
    //"SourceFlag	0",         //!< 0:太陽系外 1~12:太陽系惑星 99:Commet
    //"Coordinate	1",         //!< 1:RADEC 2:LB 3:AZEL
    //"Epoch	2",             //!< 1:B1950 2:J2000
    NULL
  };

  confInit();
  sprintf(tmp, "%s/tkb32cl.conf", dir);
  if(confAddFile(tmp)){
    /* throw "";*/
  }
  //! ダミーのパラメータを登録
  for(i = 0; srctrk[i] != NULL; i++){
    confAddStr(srctrk[i]);
  }

  if(obsFlag[0] == '\0'){
	sprintf(msg, "Please input Flag");
/*
    dialog_ok("Please input Flag");
*/
    return 1;
  }
  else if(0 == strcmp(obsFlag, "RADEC (B1950)")){
    SourceFlag = 0;
    Coordinate = 1;
    Epoch = 1;
  }
  else if(0 == strcmp(obsFlag, "RADEC (J2000)")){
    SourceFlag = 0;
    Coordinate = 1;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "LB (B1950)")){
    SourceFlag = 0;
    Coordinate = 2;
    Epoch = 1;
  }
  else if(0 == strcmp(obsFlag, "LB (J2000)")){
    SourceFlag = 0;
    Coordinate = 2;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "AZEL")){
    SourceFlag = 99;
    Coordinate = 3;
    Epoch = 2;
  }
  else if(0 == strcmp(obsFlag, "Mercury")){
    SourceFlag = 1;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Venus")){
    SourceFlag = 2;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Mars")){
    SourceFlag = 4;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Jupiter")){
    SourceFlag = 5;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Saturn")){
    SourceFlag = 6;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Uranus")){
    SourceFlag = 7;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Neptune")){
    SourceFlag = 8;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Pluto")){
    SourceFlag = 9;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Moon")){
    SourceFlag = 10;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  else if(0 == strcmp(obsFlag, "Sun")){
    SourceFlag = 11;
    Coordinate = 1;
    Epoch = 2;
    strcpy(SourceName, obsFlag);
  }
  sprintf(tmp, "SourceName %s", SourceName);
  confAddStr(tmp);
  sprintf(tmp, "SourceFlag %d", SourceFlag);
  confAddStr(tmp);
  sprintf(tmp, "Coordinate %d", Coordinate);
  confAddStr(tmp);
  sprintf(tmp, "Epoch %d", Epoch);
  confAddStr(tmp);

  //! 座標取得
  d1 = m1 = s1 = 0;
  d2 = m2 = s2 = 0;
  if(SourceFlag == 0 || SourceFlag == 99){
/*
    raH = gtk_entry_get_text(GTK_ENTRY(p->entObsXDeg));
    raM = gtk_entry_get_text(GTK_ENTRY(p->entObsXMin));
    raS = gtk_entry_get_text(GTK_ENTRY(p->entObsXSec));
    decH = gtk_entry_get_text(GTK_ENTRY(p->entObsYDeg));
    decM = gtk_entry_get_text(GTK_ENTRY(p->entObsYMin));
    decS = gtk_entry_get_text(GTK_ENTRY(p->entObsYSec));
*/
    if(raH[0] == '\0' || raM[0] == '\0' || raS[0] == '\0'
      || decH[0] == '\0' || decM[0] == '\0' || decS[0] == '\0'){
	sprintf(msg, "Please input source X Y");
/*
        dialog_ok("Please input source X Y");
*/
        return 2;
    }
    d1 = atoi(raH);
    m1 = atoi(raM);
    s1 = atof(raS);
    d2 = atoi(decH);
    m2 = atoi(decM);
    s2 = atof(decS);
  }
  sprintf(tmp, "X_HorD %d", d1);
  confAddStr(tmp);
  sprintf(tmp, "X_Min %d", m1);
  confAddStr(tmp);
  sprintf(tmp, "X_Sec %lf", s1);
  confAddStr(tmp);
  sprintf(tmp, "Y_Deg %d", d2);
  confAddStr(tmp);
  sprintf(tmp, "Y_Min %d", m2);
  confAddStr(tmp);
  sprintf(tmp, "Y_Sec %lf", s2);
  confAddStr(tmp);

  //! パラメータを表示＆記録
  confPrint();

  ret = tkb32clFuncReqInit();
  if(ret){
	sprintf(msg, "Reject Source Tracking");
/*
    dialog_ok("Reject Source Tracking");
*/
	return 3;
  }
	return 0;//normal end
/*
  callbacksSubViewParam(p);
*/
}


void
on_btnACUDriveUnlock_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqDriveUnLock();
  }
}


void
on_btnACUPrgTrk_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqProgramTracking();
  }
}


void
on_btnACUStowUnlock_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqUnStow();
  }
}


void
on_btnACUStowLock_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqStow();
  }
}


void
on_btnACUStandby_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqACUStandby();
  }
}


void
on_btnACUDriveLock_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*) user_data;
  int ret;

  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqDriveLock();
  }
}


void
on_btn1stIFGHz_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  GtkWidget* dialog = gtk_dialog_new_with_buttons(_("Signal generator frequency"), GTK_WINDOW(p->winTkb32clGUI),
                                                  GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                                  GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                                  GTK_STOCK_APPLY, GTK_RESPONSE_ACCEPT, NULL);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
  GtkWidget* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
  gtk_container_set_border_width(GTK_CONTAINER(content), 10);
  gtk_box_set_spacing(GTK_BOX(content), 6);

  GtkWidget* table = gtk_table_new(3, 2, FALSE);
  gtk_table_set_row_spacings(GTK_TABLE(table), 6);
  gtk_table_set_col_spacings(GTK_TABLE(table), 8);
  gtk_box_pack_start(GTK_BOX(content), table, FALSE, FALSE, 0);
  GtkWidget* modes[LO1_INVALID];
  modes[LO1_DEVICE] = gtk_radio_button_new_with_label(NULL, _("DeviceTable Lo1 with Doppler tracking"));
  modes[LO1_MANUAL_DOPPLER] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(modes[LO1_DEVICE]),
                                                                        _("Manual Lo1 with Doppler tracking [GHz]"));
  modes[LO1_FIXED] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(modes[LO1_DEVICE]),
                                                               _("Fixed SG output frequency [GHz]"));
  GtkWidget* entries[LO1_INVALID] = {NULL, gtk_entry_new(), gtk_entry_new()};
  double* frequencies[LO1_INVALID] = {NULL, &p->manualLo1GHz, &p->fixedSgGHz};
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(modes[p->lo1Mode]), TRUE);
  for(int i = LO1_DEVICE; i < LO1_INVALID; ++i){
    gtk_table_attach_defaults(GTK_TABLE(table), modes[i], 0, 1, i, i + 1);
    if(entries[i]){
      gtk_entry_set_width_chars(GTK_ENTRY(entries[i]), 14);
      gtk_entry_set_activates_default(GTK_ENTRY(entries[i]), TRUE);
      gtk_table_attach_defaults(GTK_TABLE(table), entries[i], 1, 2, i, i + 1);
      if(*frequencies[i] > 0){
        set_entry_number(entries[i], *frequencies[i]);
      }
      g_signal_connect(modes[i], "toggled", G_CALLBACK(manual_input_toggled), entries[i]);
      manual_input_toggled(GTK_TOGGLE_BUTTON(modes[i]), entries[i]);
    }
  }

  GtkWidget* message = gtk_label_new(_("Use Set Parameter to apply this to the next observation."));
  gtk_misc_set_alignment(GTK_MISC(message), 0, 0.5);
  gtk_box_pack_start(GTK_BOX(content), message, FALSE, FALSE, 0);
  gtk_widget_show_all(dialog);
  while(gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT){
    const Lo1FrequencyMode mode = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(modes[LO1_FIXED])) ? LO1_FIXED :
      gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(modes[LO1_MANUAL_DOPPLER])) ? LO1_MANUAL_DOPPLER : LO1_DEVICE;
    if(mode != LO1_DEVICE){
      double ghz;
      if(!read_number(entries[mode], &ghz) || !validLo1Frequency(mode, ghz)){
        gtk_label_set_text(GTK_LABEL(message), _("Enter a positive frequency in GHz."));
        gtk_widget_grab_focus(entries[mode]);
        continue;
      }
      *frequencies[mode] = ghz;
    }
    p->lo1Mode = mode;
    break;
  }
  gtk_widget_destroy(dialog);
}


void
on_btn1stIFdBm_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  const gchar* tmp;
  double amp;
  int ret;

  tmp = gtk_entry_get_text(GTK_ENTRY(p->ent1stIFdBm));
  if(tmp[0] == '\0'){
    return;
  }
  amp = atof(tmp);
  
  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSetLo1Amp(amp);
  }
}

void
on_btn1stIFdB_clicked (GtkButton * button, gpointer user_data)
{
  tParamGUI* p = (tParamGUI*)user_data;
  const gchar* tmp;
  double att;
  int ret;
  char msg[256];

  tmp = gtk_entry_get_text(GTK_ENTRY(p->ent1stIFdB));
  if(tmp[0] == '\0'){
    return;
  }
  att = atof(tmp);

  if(att > 0){
    sprintf(msg, "Invalid value ([%d] >0)", att);
    dialog_ok(msg);
    return;
  }
  
  ret = dialog_check("Do you really send the request ?");
  if(ret){
    tkb32clFuncReqSetLo1Att(att);
  }
}

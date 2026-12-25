/*
K2I Voice Box
Copyright (C) 2026 hjmeneses

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

/*
 * Fuente con la caja de voz de un auto de los 80: tres columnas de LEDs que suben y bajan con
 * el audio de una fuente (un micrófono) e indicadores NORMAL / AUTO / PURSUIT.
 *
 * El audio llega por un callback de captura en el hilo de audio: ahí solo se acumula la suma de
 * cuadrados. En video_tick se saca el RMS del intervalo, se pasa a dB y a 0..1, y se suaviza
 * (sube rápido, baja despacio) como un vúmetro.
 */

#include <obs-module.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <media-io/audio-io.h>
#include <util/threading.h>
#include <plugin-support.h>

#include <math.h>
#include <string.h>

#include "canvas-color.h"

#define S_WIDTH "width"
#define S_HEIGHT "height"
#define S_AUDIO "audio_source"
#define S_DEMO "demo"
#define S_DEMO_SPEED "demo_speed"
#define S_FLOOR "noise_floor"
#define S_SENS "sensitivity"
#define S_RELEASE "release_ms"
#define S_BUTTONS "show_buttons"
#define S_MODE "mode"
#define S_COLOR "led_color"
#define S_SCALE "scale"
#define S_GLOW "glow"
#define S_SCANLINES "scanlines"
#define S_CURVE "crt_curve"
#define S_PANEL "panel_opacity"

#define ATTACK_MS 25.0f
#define RECONNECT_S 1.0f

struct voicebox {
	obs_source_t *source;
	gs_effect_t *effect;
	gs_texrender_t *out; // solo con lienzo de 10 bits (canvas-color.h)
	gs_eparam_t *p_size, *p_nivel, *p_tiempo, *p_demo, *p_buttons, *p_mode, *p_color, *p_scale, *p_glow, *p_scan,
		*p_curve, *p_panel;

	// Ajustes
	uint32_t width, height;
	char *audio_name;
	bool demo;
	float demo_speed;
	float floor_db;
	float sensitivity;
	float release_ms;
	bool buttons;
	int mode;
	uint32_t color;
	float scale, glow, scanlines, curve, panel;

	// Audio: lo escribe el hilo de audio, lo lee video_tick
	pthread_mutex_t mutex;
	double sum_sq;
	size_t samples;
	bool muted;

	obs_weak_source_t *audio; // fuente conectada (sin referencia fuerte)
	float reconnect_in;
	float level; // suavizado, 0..1
	float time;

	obs_hotkey_id hotkeys[4];
};

static const char *voicebox_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("VoiceBox");
}

// --- Audio ----------------------------------------------------------------------------------

static void audio_capture(void *data, obs_source_t *source, const struct audio_data *audio, bool muted)
{
	UNUSED_PARAMETER(source);
	struct voicebox *vb = data;
	size_t channels = audio_output_get_channels(obs_get_audio());
	double sum = 0.0;
	for (size_t ch = 0; ch < channels && ch < MAX_AV_PLANES; ch++) {
		const float *s = (const float *)audio->data[ch];
		if (!s)
			continue;
		for (uint32_t i = 0; i < audio->frames; i++)
			sum += (double)s[i] * (double)s[i];
	}
	pthread_mutex_lock(&vb->mutex);
	vb->sum_sq += sum;
	vb->samples += (size_t)audio->frames * channels;
	vb->muted = muted;
	pthread_mutex_unlock(&vb->mutex);
}

static void disconnect_audio(struct voicebox *vb)
{
	if (!vb->audio)
		return;
	obs_source_t *src = obs_weak_source_get_source(vb->audio);
	if (src) {
		obs_source_remove_audio_capture_callback(src, audio_capture, vb);
		obs_source_release(src);
	}
	obs_weak_source_release(vb->audio);
	vb->audio = NULL;
}

// Conecta con la fuente de audio elegida si existe; si no, se reintenta cada segundo (puede
// crearse después, o renombrarse)
static void connect_audio(struct voicebox *vb)
{
	if (vb->audio) {
		obs_source_t *src = obs_weak_source_get_source(vb->audio);
		bool ok = src && strcmp(obs_source_get_name(src), vb->audio_name ? vb->audio_name : "") == 0;
		obs_source_release(src);
		if (ok)
			return;
		disconnect_audio(vb);
	}
	if (!vb->audio_name || !*vb->audio_name)
		return;
	obs_source_t *src = obs_get_source_by_name(vb->audio_name);
	if (!src)
		return;
	if (src != vb->source && (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO)) {
		obs_source_add_audio_capture_callback(src, audio_capture, vb);
		vb->audio = obs_source_get_weak_source(src);
		obs_log(LOG_INFO, "'%s': listening to '%s'", obs_source_get_name(vb->source), vb->audio_name);
	}
	obs_source_release(src);
}

// Voz simulada: cadencia silábica con pausas, como un modulador de voz
static float simulated_voice(float t)
{
	float frase = sinf(t * 1.35f) * 0.5f + 0.5f;
	float x = sinf(t * 0.72f + sinf(t * 0.29f) * 1.4f) * 0.5f + 0.5f;
	float e = fminf(fmaxf((x - 0.16f) / (0.40f - 0.16f), 0.0f), 1.0f);
	float pausa = e * e * (3.0f - 2.0f * e);
	float s1 = sinf(t * 11.4f) * 0.5f + 0.5f;
	float s2 = sinf(t * 17.9f + 1.3f) * 0.5f + 0.5f;
	float s3 = sinf(t * 6.2f + 2.6f) * 0.5f + 0.5f;
	float silabas = s1 * 0.45f + s2 * 0.30f + s3 * 0.25f;
	float nivel = pausa * (0.25f + 0.75f * frase) * (0.35f + 0.65f * silabas);
	return fminf(fmaxf(0.12f + nivel * 0.88f, 0.0f), 1.0f);
}

static void voicebox_tick(void *data, float seconds)
{
	struct voicebox *vb = data;
	vb->time += seconds;

	vb->reconnect_in -= seconds;
	if (vb->reconnect_in <= 0.0f) {
		connect_audio(vb);
		vb->reconnect_in = RECONNECT_S;
	}

	pthread_mutex_lock(&vb->mutex);
	double sum = vb->sum_sq;
	size_t n = vb->samples;
	bool muted = vb->muted;
	vb->sum_sq = 0.0;
	vb->samples = 0;
	pthread_mutex_unlock(&vb->mutex);

	float target;
	if (vb->demo) {
		target = simulated_voice(vb->time * vb->demo_speed);
	} else if (!vb->audio || muted || n == 0) {
		target = 0.0f;
	} else {
		double rms = sqrt(sum / (double)n);
		float db = rms > 1e-9 ? (float)(20.0 * log10(rms)) : -200.0f;
		float x = (db - vb->floor_db) / (0.0f - vb->floor_db);
		target = fminf(fmaxf(x * vb->sensitivity, 0.0f), 1.0f);
	}

	// Demo: tal cual (ya es suave). Micrófono: sube rápido y cae según "Caída"
	if (vb->demo) {
		vb->level = target;
	} else {
		float tau = (target > vb->level ? ATTACK_MS : fmaxf(vb->release_ms, 1.0f)) / 1000.0f;
		vb->level += (target - vb->level) * (1.0f - expf(-seconds / tau));
	}
}

// --- Ajustes --------------------------------------------------------------------------------

static void voicebox_update(void *data, obs_data_t *settings)
{
	struct voicebox *vb = data;
	vb->width = (uint32_t)obs_data_get_int(settings, S_WIDTH);
	vb->height = (uint32_t)obs_data_get_int(settings, S_HEIGHT);
	if (vb->width < 1)
		vb->width = 1;
	if (vb->height < 1)
		vb->height = 1;

	const char *name = obs_data_get_string(settings, S_AUDIO);
	if (!vb->audio_name || strcmp(vb->audio_name, name) != 0) {
		bfree(vb->audio_name);
		vb->audio_name = bstrdup(name);
		vb->reconnect_in = 0.0f; // conecta en el siguiente cuadro
	}

	vb->demo = obs_data_get_bool(settings, S_DEMO);
	vb->demo_speed = (float)obs_data_get_double(settings, S_DEMO_SPEED);
	vb->floor_db = (float)obs_data_get_double(settings, S_FLOOR);
	if (vb->floor_db > -1.0f)
		vb->floor_db = -1.0f;
	vb->sensitivity = (float)obs_data_get_double(settings, S_SENS);
	vb->release_ms = (float)obs_data_get_double(settings, S_RELEASE);
	vb->buttons = obs_data_get_bool(settings, S_BUTTONS);
	vb->mode = (int)obs_data_get_int(settings, S_MODE);
	vb->color = (uint32_t)obs_data_get_int(settings, S_COLOR);
	vb->scale = (float)obs_data_get_double(settings, S_SCALE);
	vb->glow = (float)obs_data_get_double(settings, S_GLOW);
	vb->scanlines = (float)obs_data_get_double(settings, S_SCANLINES);
	vb->curve = (float)obs_data_get_double(settings, S_CURVE);
	vb->panel = (float)obs_data_get_double(settings, S_PANEL);
}

static void set_mode(struct voicebox *vb, int mode)
{
	obs_data_t *settings = obs_source_get_settings(vb->source);
	obs_data_set_int(settings, S_MODE, mode);
	obs_source_update(vb->source, settings);
	obs_data_release(settings);
}

static void hotkey_mode(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(hotkey);
	struct voicebox *vb = data;
	if (!pressed)
		return;
	for (int m = 0; m < 4; m++)
		if (vb->hotkeys[m] == id)
			set_mode(vb, m);
}

static void *voicebox_create(obs_data_t *settings, obs_source_t *source)
{
	struct voicebox *vb = bzalloc(sizeof(struct voicebox));
	vb->source = source;
	pthread_mutex_init(&vb->mutex, NULL);

	char *path = obs_module_file("effects/voicebox.effect");
	obs_enter_graphics();
	vb->effect = gs_effect_create_from_file(path, NULL);
	obs_leave_graphics();
	bfree(path);

	if (!vb->effect) {
		obs_log(LOG_ERROR, "could not load effects/voicebox.effect");
	} else {
		gs_effect_t *e = vb->effect;
		vb->p_size = gs_effect_get_param_by_name(e, "size");
		vb->p_nivel = gs_effect_get_param_by_name(e, "nivel");
		vb->p_tiempo = gs_effect_get_param_by_name(e, "tiempo");
		vb->p_demo = gs_effect_get_param_by_name(e, "demo");
		vb->p_buttons = gs_effect_get_param_by_name(e, "mostrar_botones");
		vb->p_mode = gs_effect_get_param_by_name(e, "modo_operacion");
		vb->p_color = gs_effect_get_param_by_name(e, "color_led");
		vb->p_scale = gs_effect_get_param_by_name(e, "escala");
		vb->p_glow = gs_effect_get_param_by_name(e, "intensidad_brillo");
		vb->p_scan = gs_effect_get_param_by_name(e, "intensidad_scanlines");
		vb->p_curve = gs_effect_get_param_by_name(e, "curvatura_crt");
		vb->p_panel = gs_effect_get_param_by_name(e, "opacidad_fondo");
	}

	static const char *names[4] = {"K2IVoiceBox.ModeNone", "K2IVoiceBox.ModeNormal", "K2IVoiceBox.ModeAuto",
				       "K2IVoiceBox.ModePursuit"};
	static const char *labels[4] = {"Hotkey.None", "Hotkey.Normal", "Hotkey.Auto", "Hotkey.Pursuit"};
	for (int m = 0; m < 4; m++)
		vb->hotkeys[m] =
			obs_hotkey_register_source(source, names[m], obs_module_text(labels[m]), hotkey_mode, vb);

	voicebox_update(vb, settings);
	return vb;
}

static void voicebox_destroy(void *data)
{
	struct voicebox *vb = data;
	disconnect_audio(vb);
	obs_enter_graphics();
	gs_texrender_destroy(vb->out);
	gs_effect_destroy(vb->effect);
	obs_leave_graphics();
	pthread_mutex_destroy(&vb->mutex);
	bfree(vb->audio_name);
	bfree(vb);
}

// --- Dibujo ---------------------------------------------------------------------------------

static void voicebox_render(void *data, gs_effect_t *unused)
{
	UNUSED_PARAMETER(unused);
	struct voicebox *vb = data;
	if (!vb->effect)
		return;

	struct vec2 size;
	vec2_set(&size, (float)vb->width, (float)vb->height);
	struct vec4 color;
	vec4_from_rgba(&color, vb->color);

	gs_effect_set_vec2(vb->p_size, &size);
	gs_effect_set_float(vb->p_nivel, vb->level);
	gs_effect_set_float(vb->p_tiempo, vb->time * vb->demo_speed);
	gs_effect_set_bool(vb->p_demo, vb->demo);
	gs_effect_set_bool(vb->p_buttons, vb->buttons);
	gs_effect_set_int(vb->p_mode, vb->mode);
	gs_effect_set_vec4(vb->p_color, &color);
	gs_effect_set_float(vb->p_scale, vb->scale);
	gs_effect_set_float(vb->p_glow, vb->glow);
	gs_effect_set_float(vb->p_scan, vb->scanlines);
	gs_effect_set_float(vb->p_curve, vb->curve);
	gs_effect_set_float(vb->p_panel, vb->panel);

	const bool converted = canvas_begin(&vb->out, vb->width, vb->height);
	// La mezcla se pide completa: en un lienzo HDR, OBS llama aquí con la mezcla apagada
	gs_blend_state_push();
	gs_enable_blending(true);
	gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	while (gs_effect_loop(vb->effect, "Draw"))
		gs_draw_sprite(NULL, 0, vb->width, vb->height);
	gs_blend_state_pop();
	if (converted)
		canvas_end(vb->out);
}

static uint32_t voicebox_get_width(void *data)
{
	struct voicebox *vb = data;
	return vb->width;
}

static uint32_t voicebox_get_height(void *data)
{
	struct voicebox *vb = data;
	return vb->height;
}

// --- Propiedades ----------------------------------------------------------------------------

struct audio_list {
	obs_property_t *list;
	obs_source_t *self;
};

static bool add_audio_source(void *data, obs_source_t *src)
{
	struct audio_list *al = data;
	if (src != al->self && (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO)) {
		const char *name = obs_source_get_name(src);
		obs_property_list_add_string(al->list, name, name);
	}
	return true;
}

static bool demo_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *settings)
{
	UNUSED_PARAMETER(p);
	bool demo = obs_data_get_bool(settings, S_DEMO);
	obs_property_set_visible(obs_properties_get(props, S_DEMO_SPEED), demo);
	obs_property_set_visible(obs_properties_get(props, S_AUDIO), !demo);
	obs_property_set_visible(obs_properties_get(props, S_FLOOR), !demo);
	obs_property_set_visible(obs_properties_get(props, S_SENS), !demo);
	obs_property_set_visible(obs_properties_get(props, S_RELEASE), !demo);
	return true;
}

static obs_properties_t *voicebox_properties(void *data)
{
	struct voicebox *vb = data;
	obs_properties_t *props = obs_properties_create();
	obs_property_t *p;

	p = obs_properties_add_int(props, S_WIDTH, obs_module_text("Width"), 1, 16384, 1);
	obs_property_int_set_suffix(p, " px");
	p = obs_properties_add_int(props, S_HEIGHT, obs_module_text("Height"), 1, 16384, 1);
	obs_property_int_set_suffix(p, " px");

	p = obs_properties_add_bool(props, S_DEMO, obs_module_text("Demo"));
	obs_property_set_modified_callback(p, demo_changed);
	obs_properties_add_float_slider(props, S_DEMO_SPEED, obs_module_text("DemoSpeed"), 0.2, 3.0, 0.05);

	p = obs_properties_add_list(props, S_AUDIO, obs_module_text("AudioSource"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, obs_module_text("AudioSource.None"), "");
	struct audio_list al = {p, vb ? vb->source : NULL};
	obs_enum_sources(add_audio_source, &al);

	p = obs_properties_add_float_slider(props, S_FLOOR, obs_module_text("NoiseFloor"), -90.0, -10.0, 1.0);
	obs_property_float_set_suffix(p, " dB");
	obs_property_set_long_description(p, obs_module_text("NoiseFloor.Description"));
	p = obs_properties_add_float_slider(props, S_SENS, obs_module_text("Sensitivity"), 0.2, 4.0, 0.05);
	obs_property_set_long_description(p, obs_module_text("Sensitivity.Description"));
	p = obs_properties_add_float_slider(props, S_RELEASE, obs_module_text("Release"), 20.0, 2000.0, 10.0);
	obs_property_float_set_suffix(p, " ms");
	obs_property_set_long_description(p, obs_module_text("Release.Description"));

	obs_properties_add_bool(props, S_BUTTONS, obs_module_text("ShowButtons"));
	p = obs_properties_add_list(props, S_MODE, obs_module_text("Mode"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, obs_module_text("Mode.None"), 0);
	obs_property_list_add_int(p, "NORMAL", 1);
	obs_property_list_add_int(p, "AUTO", 2);
	obs_property_list_add_int(p, "PURSUIT", 3);

	p = obs_properties_add_color(props, S_COLOR, obs_module_text("LedColor"));
	obs_property_set_long_description(p, obs_module_text("LedColor.Description"));
	obs_properties_add_float_slider(props, S_SCALE, obs_module_text("Scale"), 0.4, 2.0, 0.05);
	obs_properties_add_float_slider(props, S_GLOW, obs_module_text("Glow"), 0.0, 2.5, 0.05);
	obs_properties_add_float_slider(props, S_SCANLINES, obs_module_text("Scanlines"), 0.0, 1.0, 0.05);
	obs_properties_add_float_slider(props, S_CURVE, obs_module_text("CrtCurve"), 0.0, 0.5, 0.02);
	obs_properties_add_float_slider(props, S_PANEL, obs_module_text("PanelOpacity"), 0.0, 1.0, 0.05);

	return props;
}

static void voicebox_defaults(obs_data_t *settings)
{
	obs_data_set_default_int(settings, S_WIDTH, 960);
	obs_data_set_default_int(settings, S_HEIGHT, 720);
	obs_data_set_default_string(settings, S_AUDIO, "");
	obs_data_set_default_bool(settings, S_DEMO, true);
	obs_data_set_default_double(settings, S_DEMO_SPEED, 1.0);
	obs_data_set_default_double(settings, S_FLOOR, -50.0);
	obs_data_set_default_double(settings, S_SENS, 1.0);
	obs_data_set_default_double(settings, S_RELEASE, 250.0);
	obs_data_set_default_bool(settings, S_BUTTONS, true);
	obs_data_set_default_int(settings, S_MODE, 2);
	obs_data_set_default_int(settings, S_COLOR, 0xFF0812FF); // rojo KITT (ABGR)
	obs_data_set_default_double(settings, S_SCALE, 1.0);
	obs_data_set_default_double(settings, S_GLOW, 1.15);
	obs_data_set_default_double(settings, S_SCANLINES, 0.35);
	obs_data_set_default_double(settings, S_CURVE, 0.14);
	obs_data_set_default_double(settings, S_PANEL, 1.0);
}

struct obs_source_info voicebox_source = {
	.id = "k2i_voicebox_source",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW,
	.icon_type = OBS_ICON_TYPE_CUSTOM,
	.get_name = voicebox_get_name,
	.create = voicebox_create,
	.destroy = voicebox_destroy,
	.update = voicebox_update,
	.get_defaults = voicebox_defaults,
	.get_properties = voicebox_properties,
	.video_tick = voicebox_tick,
	.video_render = voicebox_render,
	.get_width = voicebox_get_width,
	.get_height = voicebox_get_height,
};

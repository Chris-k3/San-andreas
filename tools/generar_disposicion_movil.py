#!/usr/bin/env python3
"""La distribucion de botones del GTA San Andreas de movil (2.00, Android/iOS) para el mando tactil de reSA.

Escribe assets/controls/layouts_movil/<disposicion>.json. Las posiciones son las de TouchDefaultPhoneWidescreen.cfg del
juego de movil (espacio de 640x448), y su conversion a pantalla es la del juego (CWidget::Update, CWidgetButton):

    centro = (x * ancho / 640, y * alto / 448)
    radio  = escala * ancho / 640, por 0.85 en pantallas de mas de 1.9:1 (SCALE_WIDE_FACTOR)
    SCALE_SMALL 17, SCALE_MEDIUM 24, SCALE_LARGE 29

Las disposiciones de reSA usan un alto de referencia de 540 y anclan cada control a un borde, asi que la conversion se
hace para una pantalla de 20:9 (1200x540, la de un Redmi Note 13 Pro), anclando a la derecha lo que esta en la mitad
derecha. Como en el movil: saltar es tocar dos veces el boton de correr y agacharse, dos veces el stick (double_tap).
Lo que el juego de movil no tiene como boton (o que hace con gestos) va en huecos libres, mas pequeno.

Uso: python3 tools/generar_disposicion_movil.py
"""
import json
import math
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SALIDA = ROOT / 'assets/controls/layouts_movil'
ALTO, ANCHO = 540, 1200
KX, KY = ANCHO / 640, ALTO / 448
ANCHA = 0.85 if ANCHO / ALTO > 1.9 else 1.0
ESCALA = {'S': 17, 'M': 24, 'L': 29}

# TouchDefaultPhoneWidescreen.cfg: WIDGET_POSITION_* -> (x, y, escala)
POS = {
    'PHONE': (606, 182, 'M'),
    'ENTER_CAR': (607, 246, 'M'),
    'TARGETING_AND_ATTACK': (607, 310, 'M'),
    'VC_SHOOT': (553, 310, 'M'),
    'VC_SHOOT_ALT': (31, 247, 'M'),
    'SKIP_CUTSCENE': (611, 34, 'M'),
    'SWAP_WEAPONS': (554, 246, 'M'),
    'MISSION_START_AND_MISSION_CANCEL': (31, 170, 'M'),
    'BUTTON_SPRINT_AND_SWIM': (603, 381, 'L'),
    'HORN': (614, 191, 'S'),
    'CAM_TOGGLE': (613, 143, 'S'),
    'CAR_SHOOT': (554, 310, 'M'),
    'VEHICLE_SHOOT_LEFT': (42, 310, 'M'),
    'VEHICLE_SHOOT_RIGHT': (97, 310, 'M'),
    'HANDBRAKE_AND_AIR_SHOOT': (607, 310, 'M'),
    'HYDRAULICS': (554, 245, 'M'),
    'ACCELERATE': (602, 380, 'L'),
    'BRAKE': (541, 381, 'L'),
    'NEGATIVE': (240, 424, 'S'),
    'POSITIVE': (390, 424, 'S'),
    'RHYTHM_UP': (560, 345, 'M'),
    'RHYTHM_DOWN': (560, 409, 'M'),
    'RHYTHM_LEFT': (512, 377, 'M'),
    'RHYTHM_RIGHT': (607, 377, 'M'),
}
# los sticks: el pulgar a pie (WIDGET_POSITION_THUMB_CIRCLE) y la direccion analogica (VEHICLE_STEER_ANALOG, la de
# serie en el movil)
PULGAR = (90, 338)
VOLANTE = (130, 338)


def boton(accion, sitio, capacidad=None, key=None, doble=None):
    x, y, escala = POS[sitio]
    tam = round(2 * ESCALA[escala] * ANCHA * KX, 1)
    return control(accion, x, y, tam, capacidad, key, doble)


def control(accion, x, y, tam, capacidad=None, key=None, doble=None, widget='button', hit=None):
    derecha = x > 320
    d = {'action': accion, 'anchor': 'right' if derecha else 'left',
         'x': round((640 - x) * KX if derecha else x * KX, 1), 'y': round(y * KY, 1),
         'size': tam, 'hit': hit or tam, 'widget': widget}
    if capacidad: d['capability'] = capacidad
    if key: d['key'] = key
    if doble: d['double_tap'] = doble
    return d


def extra(accion, anchor, x, y, tam=50, capacidad=None):
    """Un boton que el movil no tiene (o hace con un gesto), en un hueco libre, en unidades de reSA."""
    d = {'action': accion, 'anchor': anchor, 'x': x, 'y': y, 'size': tam, 'hit': tam, 'widget': 'button'}
    if capacidad: d['capability'] = capacidad
    return d


def stick(accion, centro, dinamico=False, doble=None):
    x, y = centro
    return control(accion, x, y, 120, doble=doble, widget='dynamic_stick' if dinamico else 'stick', hit=150)


PAUSA = extra('pause', 'right', 61, 56, 46)
# el timon de los aviones y helicopteros: arriba del stick, a los lados (donde el movil pone los disparos laterales,
# subidos para no pisar la direccion)
GUINADA = [extra('yaw_left', 'left', 80, 280, 56), extra('yaw_right', 'left', 180, 280, 56)]
CAMARA_PIE = extra('camera', 'right', 126, 56, 46)
CAMARA_COCHE = boton('camera', 'CAM_TOGGLE')
RADIO = [extra('radio_next', 'right', 191, 56, 46, 'radio'), extra('radio_previous', 'right', 256, 56, 46, 'radio')]
EQUIPO = [extra(a, 'right', x, 140, 50, 'team') for a, x in
          (('recruit', 170), ('follow', 240), ('stay', 310), ('dismiss', 380))]

DISPOSICIONES = {
    'on_foot': [
        PAUSA, CAMARA_PIE,
        stick('move_stick', PULGAR, dinamico=True, doble='crouch'),
        extra('map', 'left', 58, 205, 58),
        boton('sprint', 'BUTTON_SPRINT_AND_SWIM', doble='jump'),
        boton('melee', 'TARGETING_AND_ATTACK'),       # el puño; en el agua, bucear
        boton('weapon_next', 'SWAP_WEAPONS'),
        boton('enter_vehicle', 'ENTER_CAR', 'near_vehicle'),
        boton('interact', 'PHONE', 'interaction'),     # contestar el telefono, dar un regalo...
        boton('positive_response', 'POSITIVE', 'dialogue'),
        boton('negative_response', 'NEGATIVE', 'dialogue'),
        *EQUIPO,
    ],
    'combat': [
        PAUSA, CAMARA_PIE,
        stick('move_stick', PULGAR, dinamico=True, doble='crouch'),
        boton('sprint', 'BUTTON_SPRINT_AND_SWIM', doble='jump'),
        boton('aim', 'TARGETING_AND_ATTACK'),
        boton('melee', 'VC_SHOOT', 'melee_weapon'),
        boton('throw', 'VC_SHOOT', 'throwable'),
        boton('photo', 'VC_SHOOT', 'camera_tool'),
        boton('fire', 'VC_SHOOT', 'ranged'),
        boton('fire', 'VC_SHOOT_ALT', 'ranged', key='fire_izquierda'),
        boton('weapon_next', 'SWAP_WEAPONS'),
        boton('enter_vehicle', 'ENTER_CAR', 'near_vehicle'),
        extra('weapon_previous', 'right', 262, 296, 50, 'switch_back'),
        extra('reload', 'right', 262, 373, 50, 'reloadable'),
        extra('attack_alt', 'right', 262, 219, 50, 'alternate'),
        extra('target_next', 'right', 161, 219, 50, 'lock_on'),
        extra('target_previous', 'right', 340, 219, 50, 'lock_on'),
    ],
    'car': [
        PAUSA, *RADIO, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),
        boton('accelerate', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('handbrake', 'HANDBRAKE_AND_AIR_SHOOT'),
        boton('nitro', 'CAR_SHOOT'),                   # en el movil, el nitro y las armas del coche van aqui
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('horn', 'HORN'),
        boton('submission', 'MISSION_START_AND_MISSION_CANCEL', 'activity'),
        boton('hydraulics', 'HYDRAULICS', 'suspension'),
        extra('hydraulics_up', 'right', 360, 330, 54, 'suspension'),
        extra('hydraulics_down', 'right', 360, 460, 54, 'suspension'),
        extra('hydraulics_left', 'right', 430, 395, 54, 'suspension'),
        extra('hydraulics_right', 'right', 290, 395, 54, 'suspension'),
    ],
    'motorcycle': [
        PAUSA, *RADIO, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),               # adelante y atras en el stick: inclinarse, como en el movil
        boton('accelerate', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('handbrake', 'HANDBRAKE_AND_AIR_SHOOT'),
        boton('driveby', 'CAR_SHOOT', 'passenger_action'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('horn', 'HORN'),
    ],
    'bicycle': [
        PAUSA, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),
        boton('pedal', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('bmx_jump', 'HANDBRAKE_AND_AIR_SHOOT'),
        boton('pedal_fast', 'CAR_SHOOT'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('action', 'MISSION_START_AND_MISSION_CANCEL', 'activity'),
    ],
    'boat': [
        PAUSA, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),
        boton('boat_throttle', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('driveby', 'CAR_SHOOT', 'passenger_action'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('look_back', 'HYDRAULICS'),
        boton('action', 'MISSION_START_AND_MISSION_CANCEL', 'activity'),
    ],
    'helicopter': [
        PAUSA, CAMARA_COCHE,
        stick('heli_stick', VOLANTE),
        boton('ascend', 'ACCELERATE'),
        boton('descend', 'BRAKE'),
        *GUINADA,
        boton('aircraft_fire', 'HANDBRAKE_AND_AIR_SHOOT', 'primary_tool'),
        boton('aircraft_alt_fire', 'CAR_SHOOT', 'secondary_tool'),
        boton('action', 'HANDBRAKE_AND_AIR_SHOOT', 'mechanism'),  # el iman: en el movil, en el mismo sitio
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('target_lock', 'HYDRAULICS', 'lock_on'),
    ],
    'plane': [
        PAUSA, CAMARA_COCHE,
        stick('flight_stick', VOLANTE),
        boton('throttle_up', 'ACCELERATE'),
        boton('throttle_down', 'BRAKE'),
        *GUINADA,
        boton('aircraft_fire', 'HANDBRAKE_AND_AIR_SHOOT', 'primary_tool'),
        boton('aircraft_alt_fire', 'CAR_SHOOT', 'secondary_tool'),
        boton('landing_gear', 'HORN', 'retractable_gear'),  # el tren de aterrizaje es el claxon
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('look_back', 'HYDRAULICS'),
        extra('air_brake', 'right', 262, 296, 50, 'air_brakes'),
        extra('target_lock', 'right', 262, 373, 50, 'lock_on'),
    ],
    'train': [
        PAUSA, CAMARA_COCHE,
        boton('train_speed_up', 'ACCELERATE'),
        boton('train_speed_down', 'BRAKE'),
        boton('brake', 'HANDBRAKE_AND_AIR_SHOOT'),
        boton('horn', 'HORN', 'horn'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('submission', 'MISSION_START_AND_MISSION_CANCEL', 'activity'),  # la siguiente estacion
    ],
    'tank': [
        PAUSA, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),
        boton('accelerate', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('fire', 'CAR_SHOOT'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('turret_elevate', 'HYDRAULICS', 'turret_pitch'),
    ],
    'fire_engine': [
        PAUSA, CAMARA_COCHE,
        stick('steering_wheel', VOLANTE),
        boton('accelerate', 'ACCELERATE'),
        boton('brake', 'BRAKE'),
        boton('water_spray', 'CAR_SHOOT'),
        boton('exit_vehicle', 'ENTER_CAR'),
        boton('submission', 'MISSION_START_AND_MISSION_CANCEL', 'activity'),
    ],
    'lowrider': [
        PAUSA,
        boton('rhythm_up', 'RHYTHM_UP'),
        boton('rhythm_down', 'RHYTHM_DOWN'),
        boton('rhythm_left', 'RHYTHM_LEFT'),
        boton('rhythm_right', 'RHYTHM_RIGHT'),
    ],
    'cutscenes': [
        boton('skip_cutscene', 'SKIP_CUTSCENE', 'skippable'),
    ],
}

# lo que se ve a la vez nunca se pisa (los que comparten sitio en el movil, con capacidades que no coinciden)
EXCLUSIVAS = [{'melee_weapon', 'throwable', 'camera_tool', 'ranged'}, {'primary_tool', 'mechanism'}]


def comprobar(nombre, controles):
    for ancho in (ANCHO, 1170, 960):
        def sitio(c):
            return (ancho - c['x'] if c['anchor'] == 'right' else c['x'], c['y'], c['hit'] / 2)
        for c in controles:
            x, y, r = sitio(c)
            assert r <= x <= ancho - r and r <= y <= ALTO - r, f'{nombre}/{ancho}: {c["action"]} se sale'
        for a, b in combinations(controles, 2):
            ca, cb = a.get('capability'), b.get('capability')
            if ca != cb and any(ca in g and cb in g for g in EXCLUSIVAS):
                continue
            if a['action'] == b['action'] and a.get('key') == b.get('key'):
                raise AssertionError(f'{nombre}: {a["action"]} repetido sin key')
            (xa, ya, ra), (xb, yb, rb) = sitio(a), sitio(b)
            if ancho == ANCHO:  # en 20:9 como en el movil; mas estrecho, solo que no se salgan
                assert math.hypot(xa - xb, ya - yb) >= ra + rb - 1.5, \
                    f'{nombre}: {a.get("key", a["action"])} pisa {b.get("key", b["action"])}'


def main():
    SALIDA.mkdir(parents=True, exist_ok=True)
    for nombre, controles in DISPOSICIONES.items():
        comprobar(nombre, controles)
        doc = {'version': 1, 'id': nombre, 'reference_height': ALTO,
               'note': 'Distribucion del GTA SA de movil (TouchDefaultPhoneWidescreen.cfg), para 20:9. '
                       'Generado por tools/generar_disposicion_movil.py',
               'controls': controles}
        (SALIDA / f'{nombre}.json').write_text(json.dumps(doc, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'{len(DISPOSICIONES)} disposiciones en {SALIDA.relative_to(ROOT)}')


if __name__ == '__main__':
    main()

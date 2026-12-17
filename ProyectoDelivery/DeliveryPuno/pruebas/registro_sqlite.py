"""Prueba de regresión SQL. Solo usa memoria; no abre la base real.
Ejecutar opcionalmente: python pruebas/registro_sqlite.py
No requiere Python para ejecutar DeliveryPuno.
"""
import sqlite3
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
schema = (root / 'modelo/tablas.sql').read_text(encoding='utf-8')
source = (root / 'controlador/Sistema.cpp').read_text(encoding='utf-8')
helper = source.split('static int nuevoCodigoMensajero', 1)[1].split('.value(0)', 1)[0]
allocator = ''.join(re.findall(r'"([^"]+)"', helper))
insert = 'INSERT INTO mensajeros(id,nombre,vehiculo,placa,lat,lon) VALUES(?,?,?,?,?,?)'
assert insert in source

for scenario in ('limpia', 'flota', 'acceso', 'bajas', 'pedidos', 'combinado'):
    db = sqlite3.connect(':memory:', isolation_level=None)
    db.executescript(schema)
    db.execute('PRAGMA foreign_keys=ON')
    db.execute("INSERT INTO cuentas VALUES(1,'Vendedor','Tienda','tienda@demo.pe',X'01',X'02','900000000','Puno',0,0)")
    db.execute("INSERT INTO cuentas VALUES(2,'Cliente','Cliente','cliente@demo.pe',X'01',X'02','900000001','Puno',0,0)")
    db.execute("INSERT INTO negocios VALUES(1,'Tienda','Comida')")
    db.execute(insert, (1, 'Activo', 'Moto', 'ACTIVO', 0, 0))
    db.execute('INSERT INTO flota(mensajero,negocio) VALUES(1,1)')
    db.execute('PRAGMA foreign_keys=OFF')
    if scenario in ('flota', 'combinado'):
        db.execute('INSERT INTO flota(mensajero,negocio) VALUES(2,1)')
    if scenario in ('acceso', 'combinado'):
        db.execute("INSERT INTO acceso_reparto(mensajero,correo,sal,clave) VALUES(3,'antiguo@demo.pe',X'01',X'02')")
    if scenario in ('bajas', 'combinado'):
        db.execute('INSERT INTO bajas_locales VALUES(1,4)')
    if scenario in ('pedidos', 'combinado'):
        db.execute('INSERT INTO pedidos(cliente,tienda,mensajero,km,envio,total,estado) VALUES(2,1,5,1,450,1000,3)')
    db.execute('PRAGMA foreign_keys=ON')
    assert db.execute('PRAGMA foreign_keys').fetchone()[0] == 1
    # Reproduce el mensaje exacto del usuario con el registro antiguo.
    if scenario in ('flota', 'combinado'):
        db.execute('BEGIN IMMEDIATE')
        try:
            old = db.execute("INSERT INTO mensajeros(nombre,vehiculo,placa,lat,lon) VALUES('Pepe','Bici','45FGH',0,0)").lastrowid
            db.execute('INSERT INTO flota(mensajero,negocio) VALUES(?,1)', (old,))
            raise AssertionError('Se esperaba conflicto de flota')
        except sqlite3.IntegrityError as e:
            assert str(e) == 'UNIQUE constraint failed: flota.mensajero', str(e)
        finally:
            db.rollback()
    before = set(db.execute('PRAGMA foreign_key_check'))
    expected = {'limpia': 2, 'flota': 3, 'acceso': 4, 'bajas': 5, 'pedidos': 6, 'combinado': 6}[scenario]
    for i, (name, plate, email) in enumerate([('Pepe','45FGH','pepe@demo.pe'), ('Tony','45GH7','tony@demo.pe')]):
        db.execute('BEGIN IMMEDIATE')
        new_id = db.execute(allocator).fetchone()[0] + 1
        assert new_id == expected + i
        db.execute(insert, (new_id, name, 'Bici', plate, -15.818675, -70.041105))
        db.execute('INSERT INTO flota(mensajero,negocio) VALUES(?,1)', (new_id,))
        db.execute('INSERT INTO acceso_reparto(mensajero,correo,sal,clave) VALUES(?,?,?,?)', (new_id,email,b'salt',b'hash'))
        db.commit()
        assert db.execute('SELECT m.nombre,f.negocio,a.correo FROM mensajeros m JOIN flota f ON f.mensajero=m.id JOIN acceso_reparto a ON a.mensajero=m.id WHERE m.id=?', (new_id,)).fetchone() == (name, 1, email)
        assert db.execute('SELECT COUNT(*) FROM pedidos WHERE mensajero=?', (new_id,)).fetchone()[0] == 0
    assert set(db.execute('PRAGMA foreign_key_check')) == before
    assert db.execute('SELECT nombre FROM mensajeros WHERE id=1').fetchone()[0] == 'Activo'
    db.close()
    print('OK:', scenario, '- 2 altas nuevas, sin reasignar referencias antiguas')

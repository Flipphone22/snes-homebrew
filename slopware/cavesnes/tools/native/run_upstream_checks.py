"""Exercise source routines and SNES transfer boundaries without an emulator.

Run through WSL. This complements native ROM execution; it does not replace it.
"""
from pathlib import Path
import hashlib,json,os,subprocess

ROOT=Path(__file__).resolve().parents[2]

def function(source,signature):
    start=source.index(signature);body=source.index('{',start);end=body+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]

def main():
    out=ROOT/'out/upstream-checks';out.mkdir(parents=True,exist_ok=True)
    paths=['src/entity.c','src/ai/item.c','src/ai/misery.c','src/vdp.c','src/weapon.c',
           'src/stage.c','src/stage.h','src/snes_video.c','src/snes_video.h','src/player.c','src/ai/coreu.c','src/ai/doctor.c','src/ai/doctorm.c','src/ai/core.c','src/ai/ballos.c','src/ai/endgame.c','src/common.h','src/db/npc.c','shared/src/snes_limits.h','tools/native/test_entity_pool.c','tools/native/run_upstream_checks.py']
    inputs={p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    extracted=function((ROOT/'src/entity.c').read_text(),'void entity_drop_powerup(')
    rng=function((ROOT/'src/vdp.c').read_text(),'uint16_t random(void)')
    rng=rng.replace('random(void)','random_sequence(void)')
    generated=out/'routines.c'
    weapon=(ROOT/'src/weapon.c').read_text()
    direction=weapon[weapon.index('#define FIREDIR'):weapon.index('\n\n',weapon.index('#define FIREDIR'))]
    core=(ROOT/'src/ai/coreu.c').read_text()
    doctor=(ROOT/'src/ai/doctor.c').read_text()
    muscle=(ROOT/'src/ai/doctorm.c').read_text()
    ca=core.index('static const struct');cb=core.index('};',ca)+2
    generated.write_text('#include "ai/ai_common.h"\n#include "gamemode.h"\nstatic uint16_t random_seed=1;\n'+rng+'\n'+extracted+'\n'+
        direction+'\n'+function(weapon,'static inline void set_extent_box(')+'\n'+
        function(weapon,'void weapon_fire_machinegun(')+'\n'+
        function((ROOT/'src/stage.c').read_text(),'void stage_replace_block(')+'\n'+
        '#define NUM_BBOXES 4\n#define angle jump_time\n'+core[ca:cb]+'\n'+function(core,'void ai_ud_hitbox(')+'\n'+
        function(core,'static void CreateSpinner(int32_t x, int32_t y)\n{')+'\n'+
        'void test_spawn_spinners(int32_t x,int32_t y) { CreateSpinner(x,y); }\n'+
        '\n'.join(function(core,'void '+name+'(') for name in ['ai_ud_smoke','ai_ud_spinner','ai_ud_spinner_trail'])+'\n'+
        '\n'.join(function(doctor,'void '+name+'(') for name in ['ai_doctor_shot','ai_doctor_blast','ai_doctor_shot_trail'])+'\n'+
        function((ROOT/'src/ai/endgame.c').read_text(),'void ai_cloud_spawner(')+'\n'+
        function(muscle,'static void do_redsplode(Entity *e) {')+'\n'+
        function(muscle,'static void run_red_drip(Entity *e) {')+'\n'+
        'void test_redsplode(Entity *e) { do_redsplode(e); }\nvoid test_red_drip(Entity *e) { run_red_drip(e); }\n'+
        function((ROOT/'src/stage.c').read_text(),'static uint8_t decompress_slz(')+'\n'+
        'uint8_t test_slz(const uint8_t *in,uint8_t *out,uint16_t cap) { return decompress_slz(in,out,cap); }\n')
    env=dict(os.environ,TMPDIR=str(out));commands=[]
    def run(command):
        r=subprocess.run(list(map(str,command)),capture_output=True,text=True,env=env,cwd=ROOT)
        commands.append(dict(command=list(map(str,command)),exit_code=r.returncode,output=r.stdout+r.stderr))
        assert r.returncode==0,r.stdout+r.stderr
        print(r.stdout,end='')
    run(['gcc','-std=c11','-O2','-fno-builtin','-ffunction-sections','-fdata-sections',
         '-fsanitize=undefined','-fno-sanitize-recover=all',
         '-include','port/native/compat.h','-Ishared/src','-Isrc','-I.',
         ROOT/'tools/native/test_upstream_ai.c',ROOT/'src/ai/misery.c',ROOT/'src/ai/item.c',ROOT/'src/ai/doctorm.c',generated,
         '-Wl,--gc-sections','-o',out/'ai'])
    run([out/'ai'])
    run(['gcc','-O2','-Ishared/src',ROOT/'tools/native/test_snes_limits.c','-o',out/'limits'])
    run([out/'limits'])
    player=(ROOT/'src/player.c').read_text()
    oam=out/'oam.c'
    oam.write_text('#include "common.h"\n#include "snes_regs_xc.h"\n#include "snes_limits.h"\nextern union uOAMCopy GLOBAL_OAMCopy;\n'+
        function(player,'static uint8_t calcOAMTable2Byte(')+'\n'+function(player,'void manual_oam_set(')+'\n'+function(player,'void manual_oam_clear('))
    run(['gcc','-std=c11','-O2','-fno-builtin','-include','port/native/compat.h','-Isrc','-Ishared/src',
         ROOT/'tools/native/test_oam.c',oam,'-o',out/'oam'])
    run([out/'oam'])
    entity=(ROOT/'src/entity.c').read_text()
    pool=out/'pool.c'
    pool.write_text('#include "common.h"\n#include "entity.h"\n#include "effect.h"\n#include "snes_limits.h"\n#include "boss_bar.h"\n#include "tsc.h"\n'+
        entity[entity.index('#define MAX_ENTITIES'):entity.index('#define LIST_PUSH')]+
        '\nEntity *test_pool_allocate(void) { return entity_pool_allocate(); }\n'+
        'void test_pool_release(Entity *e) { entity_pool_release(e); }\n'+
        'uint16_t test_pool_count(void) { return entity_free_count; }\n')
    run(['gcc','-std=c11','-O2','-fno-builtin','-include','port/native/compat.h','-Isrc','-Ishared/src',
         ROOT/'tools/native/test_entity_pool.c',pool,'-o',out/'pool'])
    run([out/'pool'])
    membership=out/'membership.c'
    membership.write_text('#include "ai/ai_common.h"\n#include <assert.h>\n#include <stdio.h>\n'+
        'static uint16_t active_doctor_trails;\nEntity *entityList,*inactiveList;\n'+
        entity[entity.index('#define LIST_PUSH'):entity.index('// Heightmaps')]+
        function(entity,'uint16_t entities_count_by_type(')+'''\nint main(void) {
    Entity a={0},b={0},c={0};Entity *e;
    a.type=b.type=OBJ_DOCTOR_SHOT_TRAIL;c.type=OBJ_DOCTOR_BLAST;
    LIST_PUSH(entityList,&a);LIST_PUSH(entityList,&b);LIST_PUSH(entityList,&c);
    assert(entities_count_by_type(OBJ_DOCTOR_SHOT_TRAIL)==2);
    assert(entities_count_by_type(OBJ_DOCTOR_BLAST)==1);
    e=&a;LIST_MOVE(entityList,inactiveList,e);
    assert(entities_count_by_type(OBJ_DOCTOR_SHOT_TRAIL)==1);
    LIST_MOVE(inactiveList,entityList,e);
    assert(entities_count_by_type(OBJ_DOCTOR_SHOT_TRAIL)==2);
    /* Head removal uses the list expression, as LIST_CLEAR does. */
    while(entityList) { LIST_REMOVE(entityList,entityList); }
    assert(!active_doctor_trails);
    puts("PASS actual active-list trail counts: insertion, removal, activation, deactivation, head clear");
}\n''')
    # List macros take an lvalue object pointer, just like the game callers.
    text=membership.read_text().replace('LIST_PUSH(entityList,&a);LIST_PUSH(entityList,&b);LIST_PUSH(entityList,&c);',
        'e=&a;LIST_PUSH(entityList,e);e=&b;LIST_PUSH(entityList,e);e=&c;LIST_PUSH(entityList,e);')
    membership.write_text(text)
    run(['gcc','-std=c11','-O2','-fno-builtin','-include','port/native/compat.h','-Isrc','-Ishared/src',membership,'-o',out/'membership'])
    run([out/'membership'])
    fake=out/'fake';fake.mkdir(exist_ok=True)
    (fake/'snes_regs_xc.h').write_text('#include <stdint.h>\nextern uint8_t test_hvbjoy,test_region;\nuint8_t test_counter(void);\n#define REG_HVBJOY test_hvbjoy\n#define REG_STAT78 test_region\n#define REG_SLHV 0\n#define REG_OPVCT test_counter()\nextern uint8_t test_vmain;extern uint16_t test_vmadd;\nuint16_t *test_vmdata(void);\n#define REG_VMAIN test_vmain\n#define REG_VMADD test_vmadd\n#define REG_VMDATA (*test_vmdata())\n')
    run(['gcc','-std=c11','-O2','-fno-builtin','-I'+str(fake),'-Isrc','-Ishared/src',
         ROOT/'tools/native/test_video_queue.c',ROOT/'src/snes_video.c','-o',out/'video-queue'])
    run([out/'video-queue'])
    assert all(hashlib.sha256((ROOT/p).read_bytes()).hexdigest()==h for p,h in inputs.items())
    (out/'results.json').write_text(json.dumps(dict(status='passed',source_hashes=inputs,commands=commands),indent=2)+'\n')

if __name__=='__main__':main()

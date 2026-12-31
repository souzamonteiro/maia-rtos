"""Exercise the native compiler through its RV32 execution path."""
from pathlib import Path
import subprocess
import tempfile
import sys

compiler = Path(sys.argv[1]).resolve()
cases = {
    'inline_import': (8, 'return math.pow(2,3);', 'import maia.math; '),
    'binary': (10, 'return 0b1010;'),
    'shift': (8, 'i32 x=1; x<<=3; return x;'),
    'compound': (6, 'i32 x=23; x/=2; x%=8; x|=4; x^=1; x&=7; return x;'),
    'element': (9, 'i32[2] a; a[0]=4; i32 i=0; a[i++] <<= 1; return a[0]+i;'),
    'deref': (5, 'i32 n=10; i32* p=&n; *p >>= 1; return n;'),
    'and': (0, 'i32 i=0; i32 j=0 && ++i; return i;'),
    'or': (1, 'i32 i=0; i32 j=4 || ++i; return i+j;'),
    'logical_rhs': (12, 'i32 i=0; i32 j=1 && ++i; i32 k=0 || ++i; return i+5*(j+k);'),
    'ternary': (42, 'i32 x=3; return x==3 ? 42 : 1;'),
    'nested': (7, 'i32 i=0; i32 x=0 ? ++i : 1 ? 7 : ++i; return x+i;'),
    'float': (4, 'f32 x=1 ? 4.5 : 7.5; i32 n=x; return n;'),
    'do': (3, 'i32 i=0; do {i++;} while(i<3); return i;'),
    'do_continue': (2, 'i32 i=0; do { i++; continue; } while(i<2); return i;'),
    'while': (4, 'i32 i=0; while(i<8){i++; if(i==4){break;}} return i;'),
    'for': (4, 'i32 c=0; for(i32 i=0;i<6;i++){if(i==2){continue;} if(i==4){break;} c+=i;}return c;'),
    'no_condition': (3, 'i32 i=0; for(;;i++){ if(i==3){break;} } return i;'),
    'switch': (42, 'i32 x=1; switch(x){case 1: return 42; default: return 3;} return 4;'),
    'fallthrough': (7, 'i32 n=0; i32 x=1; switch(x++){case 1:n=2;case 2:n+=3;break;default:n=90;}return n+x;'),
    'default': (5, 'switch(9){case 1:return 2; default:i32 val=5;return val;}return 0;'),
    'nested_jump': (23, '''i32 n=0;
        for(i32 i=0;i<4;i++){
            switch(i){case 0:continue; case 2:break; default:n+=10;}
            n++;
        } return n;'''),
    'cleanup': (4, '''i32 n=0; for(i32 i=0;i<3;i++){
        defer n+=2; if(i==0){continue;} break;
    } return n;'''),
    'foreach': (5, 'i32[2] a; a[0]=2;a[1]=3;i32 s=0;foreach(i32 x:a){s+=x;}return s;'),
    'foreach_param': (6, 'i32[3] a; a[0]=1;a[1]=2;a[2]=3;return sum(a);',
                      'i32 sum(i32[3] a){i32 n=0;foreach(i32 v:a){n+=v;}return n;}'),
    'foreach_nested': (9, '''i32[2] a; a[0]=1;a[1]=2;i32 n=0;
        foreach(i32 x:a){foreach(i32 y:a){n+=x*y;}}return n;'''),
    'exponent': (20, 'f32 n=2e1; i32 x=n; return x;'),
    'short_circuit': (2, '''i32 i=0; if (0 && ++i){return 9;}
        if (1 || ++i){ i+=2; } return i;'''),
    'do_once': (1, 'i32 n=0; do {n++;} while(0);return n;'),
    'for_no_step': (4, 'i32 n=0; for(;n<4;){n++;}return n;'),
    'foreach_jump': (5, '''i32[4] a; a[0]=1;a[1]=2;a[2]=4;a[3]=8;i32 s=0;
        foreach(i32 x:a){if(x==2){continue;} if(x==8){break;} s+=x;} return s;'''),
    'foreach_alias': (22, '''i32[2] a; a[0]=4;a[1]=6;i32 i=2;
        foreach(i32 x:a){foreach(i32 x:a){i+=x;}}return i;'''),
    'switch_no_match': (6,'i32 n=6; switch(n){case 1:n=7;break;}return n;'),
    'switch_once': (3,'i32 x=0; switch(++x){case 0:return 9;case 1:x+=2;break;}return x;'),
    'return_cleanup': (42,'i32 n=1; defer n+=8; return 42;'),
    'skip_cleanup': (1,'i32 n=1; if(0){defer n+=8;}return n;'),
    'nested_cleanup': (5, '''i32 n=0;for(i32 i=0;i<2;i++){defer n+=1;
        switch(i){case 0:defer n+=2; continue; default:break;} n+=1;}return n;'''),
    'global': (10,'n <<= 1; return n++;','i32 n=5;'),
    'member': (20,'Value v; v.n=5; v.n<<=2; return v.n;','struct Value {i32 n;};'),
    'overload': (12, 'A a; B b; return choose(&a,1)*10+choose(&b,1);',
                 'struct A {i32 a;}; struct B {i32 b;}; i32 choose(A* a,i32 n){return 1;} i32 choose(B* b,i32 n){return 2;}'),
    'invalid_overload': (None, 'return pick(2.0);',
                         'i32 pick(i32 a){return 1;} i32 pick(string b){return 2;}'),
    'ambiguous': (None, 'return pick(null);',
                  'i32 pick(i32* a){return 1;} i32 pick(string b){return 2;}'),
    'break_error': (None, 'break;'),
    'continue_error': (None, 'switch(0){case 0:continue;}'),
    'foreach_error': (None, 'i32 x=2; foreach(i32 v:x){return v;}return 0;'),
}
failures = []
with tempfile.TemporaryDirectory() as tmp:
    # Simulate a sibling with the same short name as a qualified import.
    (Path(tmp) / 'math.ms').write_text('invalid local source')
    cases['qualified'] = (8, 'return math.pow(2,3);', 'import maia.math;\n')
    for name, (expected, body, *prefix) in cases.items():
        source = Path(tmp) / (name + '.ms')
        source.write_text(''.join(prefix) + 'i32 main(){' + body + '}\n')
        result = subprocess.run([compiler, source, '-I', 'lib', '--run'], capture_output=True, text=True, timeout=10)
        if expected is None:
            ok = result.returncode == 1 and 'Code generation error' in result.stderr
        else:
            ok = result.returncode == expected and result.stdout.strip() == str(expected)
        if not ok:
            failures.append(name)
            print(name, 'expected', expected, 'got', result.returncode, result.stderr[:140])
print(len(cases) - len(failures), 'of', len(cases), 'passed')
sys.exit(bool(failures))

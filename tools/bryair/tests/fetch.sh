export ASAN_OPTIONS=detect_leaks=0 no_proxy=127.0.0.1
F=$1; ok() { if [ "$2" = "$3" ]; then echo "ok    $1"; else echo "WRONG $1: $2, not $3"; fi; }
mkdir -p srv out; head -c 3000000 /dev/urandom > srv/big; touch -d "2020-05-01 10:00:00 UTC" srv/big; echo hi > "srv/a b.txt"
cat > srv.py <<'P'
import http.server,os,socketserver,re
class H(http.server.SimpleHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(s,*a): open('log','a').write(s.requestline+' | '+str(s.headers.get('User-Agent'))+' '+str(s.headers.get('Range'))+' '+str(s.headers.get('Referer'))+'\n')
    def do_GET(s):
        if s.path.startswith('http://'): s.path=s.path.split('/',3)[3]; s.path='/'+s.path
        if s.path=='/moved': s.send_response(302); s.send_header('Location','/big'); s.send_header('Content-Length','0'); s.end_headers(); return
        if s.path=='/half': s.send_response(200); s.send_header('Content-Length','1000'); s.end_headers(); s.wfile.write(b'x'*500); s.close_connection=True; return
        if s.path=='/err': s.send_response(503); s.send_header('Content-Length','0'); s.end_headers(); return
        r=s.headers.get('Range')
        if r:
            p=s.translate_path(s.path); size=os.path.getsize(p); o=int(re.match(r'bytes=(\d+)-',r)[1])
            if o>=size: s.send_response(416); s.send_header('Content-Range','bytes */%d'%size); s.send_header('Last-Modified',s.date_time_string(os.path.getmtime(p))); s.send_header('Content-Length','0'); s.end_headers(); return
            s.send_response(206); s.send_header('Content-Range','bytes %d-%d/%d'%(o,size-1,size)); s.send_header('Last-Modified',s.date_time_string(os.path.getmtime(p))); s.send_header('Content-Length',str(size-o)); s.end_headers(); f=open(p,'rb'); f.seek(o); s.wfile.write(f.read()); return
        super().do_GET()
os.chdir('srv'); socketserver.ThreadingTCPServer.allow_reuse_address=True
socketserver.ThreadingTCPServer(('127.0.0.1',8077),H).serve_forever()
P
python3 srv.py & P=$!; sleep 1; U=http://127.0.0.1:8077; cd out
$F -q $U/big; cmp big ../srv/big; ok "a file" $? 0; ok "its time" "$(stat -c %Y big)" 1588327200
ok size "$($F -s $U/big)" 3000000
$F -q "$U/a%20b.txt"; ok "name with a space" "$(cat 'a b.txt')" hi
ok stdout "$($F -qo - "$U/a%20b.txt")" hi
mkdir d; $F -q -o d $U/moved; cmp d/moved ../srv/big; ok "moved, into a folder" $? 0
$F -qA $U/moved 2>e; ok "-A" "$?" 1; cat e
$F -q $U/none 2>e; ok "not there" "$? $(cat e)" "1 fetch: $U/none: Not Found"
$F -q $U/half 2>e; ok "half of it" "$? $(ls half 2>/dev/null)" "1 "; $F -qR $U/half 2>e; ok "-R keeps it" "$(wc -c < half)" 500
head -c 1000000 ../srv/big > big; touch -d @1588327200 big; $F -qr $U/big; cmp big ../srv/big; ok "going on" $? 0; grep -c "bytes=1000000" ../srv/log
$F -qr $U/big; ok "all there" $? 0
head -c 1000 ../srv/"a b.txt" > big; printf 12345 >> big; $F -qr $U/big; cmp big ../srv/big; ok "another one: from the start" $? 0
: > ../srv/log; $F -qm $U/big; ok "-m" "$(grep -c GET ../srv/log)" 0; touch big; $F -qm $U/big;  ok "-m, other time" "$(grep -c GET ../srv/log)" 1
: > ../srv/log; $F -q -i big -o n $U/big; ok "-i, not newer" "$? $(ls n 2>/dev/null)" "0 "
$F -q -S 5 -o n $U/big 2>e; ok "-S" "$? $(cat e)" "1 fetch: $U/big: size mismatch: expected 5, actual 3000000"
$F -q -S 3000000 -o n $U/big; ok "-S right" $? 0
$F -1q $U/none $U/big $U/never 2>/dev/null; ok "-1" $? 0
timeout 4 $F -qa -w 1 $U/err 2>e; ok "-a" "$(grep -c again e)" 4
$F -q --no-verify-peer $U/big 2>e; ok "no way around checks" "$? $(cat e)" "1 fetch: --no-verify-peer isn't supported"
$F -q ftp://x/y 2>e; ok ftp "$? $(cat e)" "1 fetch: ftp://x/y: this only knows http, https and file"
$F -q -o f2 file://$PWD/big; cmp f2 big; ok "file:" $? 0; $F -ql -o f3 file://$PWD/big; ok "-l" "$(readlink f3)" $PWD/big
$F -q file://$PWD/big 2>/dev/null; ok "onto itself" "$? $(wc -c < big)" "1 3000000"
: > ../srv/log; no_proxy= http_proxy=http://127.0.0.1:8077 $F -q -o viaproxy --user-agent="A B" --referer=http://r/ http://somewhere.test/big; cmp viaproxy big; ok "through a proxy" "$? $(cat ../srv/log)" "0 GET http://somewhere.test/big HTTP/1.1 | A B None http://r/"
$F -o /dev/null $U/big; ok "/dev/null" $? 0; ls -l /dev/null
SSL_CA_CERT_FILE=/root/.ccr/ca-bundle.crt $F -o x.sig https://pkg.freebsd.org/FreeBSD:16:amd64/latest/Latest/pkg.pkg.sig; ok "https" "$? $(wc -c < x.sig)" "0 727"
kill $P

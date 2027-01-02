#!/bin/sh
# Builds the modules, loads them into a real Envoy and checks what the client and upstream see.
set -eu
cd "$(dirname "$0")/.."

image=envoy-dynamic-modules-blood:e2e
docker build -t "$image" -f e2e/Dockerfile .

id=$(docker run -d -p 127.0.0.1::10000 -p 127.0.0.1::10001 -p 127.0.0.1::10002 \
  -p 127.0.0.1::10003 -p 127.0.0.1::10004 -p 127.0.0.1::10005 \
  -p 127.0.0.1::10006 -p 127.0.0.1::9901 "$image")
trap 'docker rm -f "$id" >/dev/null' EXIT

fail() {
  echo "FAIL: $1" >&2
  docker logs "$id" 2>&1 | tail -n 30 >&2
  exit 1
}

# request PORT [CURL_ARGS...]: prints "STATUS HEADER", where HEADER is what the upstream received.
request() {
  addr=$(docker port "$id" "$1/tcp" | head -n 1)
  shift
  curl -sS -m 10 -o /dev/null -w '%{http_code} %header{x-upstream-saw}\n' "$@" "http://$addr/"
}

# expect NAME WANT PORT [CURL_ARGS...]
expect() {
  name=$1 want=$2
  shift 2
  got=$(request "$@") || fail "$name: no response"
  [ "$got" = "$want" ] || fail "$name: got '$got', want '$want'"
  echo "ok: $name"
}

# expect_result NAME WANT PORT [CURL_ARGS...]: like expect, for the x-result header that the client received.
expect_result() {
  name=$1 want=$2 port=$3
  shift 3
  got=$(curl -sS -m 10 -o /dev/null -w '%{http_code} %header{x-result}' "$@" \
    "http://$(docker port "$id" "$port/tcp" | head -n 1)/") || fail "$name: no response"
  [ "$got" = "$want" ] || fail "$name: got '$got', want '$want'"
  echo "ok: $name"
}

# expect_counter NAME WANT COUNTER
expect_counter() {
  got=$(curl -sS -m 10 "http://$(docker port "$id" 9901/tcp | head -n 1)/stats?filter=$3") || fail "$1: no response"
  [ "$got" = "dynamicmodulescustom.$3: $2" ] || fail "$1: got '$got', want $2"
  echo "ok: $1"
}

request 10000 --retry 20 --retry-delay 1 --retry-all-errors >/dev/null || fail "Envoy did not start"

expect "hello adds the header" "200 hello" 10000
expect "another listener has its own config" "200 other" 10005
expect "state starts fresh for each request" "200 count-1" 10001
expect "state starts fresh for each request (2nd)" "200 count-1" 10001
expect "a missing header is not found" "200 missing" 10003 -H "x-probe: read"
expect "a header is read" "200 3:one:true [one]" 10003 -H "x-probe: read" -H "x-in: one"
expect "another value is not equal" "200 3:two:false [two]" 10003 -H "x-probe: read" -H "x-in: two"
expect "an empty header is not missing" "200 0::false []" 10003 -H "x-probe: read" -H "x-in;"
expect "all values of a repeated header are read" "200 3:one:true [one][two]" 10003 \
  -H "x-probe: read" -H "x-in: one" -H "x-in: two"
expect "setting an empty value removes the header" "200 missing" 10003 -H "x-probe: set-empty" -H "x-in: one"
expect "removing deletes all values" "200 missing" 10003 -H "x-probe: remove" -H "x-in: one" -H "x-in: two"
expect "adding a value keeps the others, and an empty one is refused" "200 3:one:true [one][two] true false" 10003 \
  -H "x-probe: add" -H "x-in: one"
expect "all request headers are listed" "200 [x-in-a=1][x-in-b=][x-in-a=two words]" 10003 \
  -H "x-probe: list" -H "x-in-a: 1" -H "x-in-b;" -H "x-in-a: two words"
expect_counter "a counter starts at 0" 0 e2e_probes
expect "a filter can add to a counter" "200 true" 10003 -H "x-probe: count"
expect "another filter can add to the same counter" "200 true" 10003 -H "x-probe: count"
expect_counter "the counter adds up" 4 e2e_probes
expect "send_response does not reach the upstream" "403 " 10003 -H "x-probe: respond"
body=$(curl -sS -m 10 -H "x-probe: respond" "http://$(docker port "$id" 10003/tcp | head -n 1)/")
[ "$body" = "denied" ] || fail "send_response: got the body '$body'"
echo "ok: send_response sends the body"
sent=$(curl -sS -m 10 -i -H "x-probe: respond" "http://$(docker port "$id" 10003/tcp | head -n 1)/" | tr -d '\r' | grep -E '^x-(sent|empty):' | tr '\n' '|')
[ "$sent" = "x-sent: one|x-sent: two words|x-empty: |" ] || fail "send_response: got the headers '$sent'"
echo "ok: send_response sends the headers"
expect "send_response works without headers" "403 " 10003 -H "x-probe: respond-plain"
expect "api-key denies a request without a key" "401 " 10006
expect "api-key denies a wrong key" "401 " 10006 -H "x-api-key: wrong"
expect "api-key denies a repeated key" "401 " 10006 -H "x-api-key: secret" -H "x-api-key: secret"
expect "api-key lets the right key through" "200 " 10006 -H "x-api-key: secret"
expect_counter "api-key counts only the denied requests" 3 api_key_denied
auth=$(curl -sS -m 10 -o /dev/null -w '%header{www-authenticate}' "http://$(docker port "$id" 10006/tcp | head -n 1)/")
[ "$auth" = "ApiKey" ] || fail "api-key: got www-authenticate '$auth'"
echo "ok: api-key tells the client how to authenticate"
key=$(curl -sS -m 10 -o /dev/null -w '%header{x-upstream-key}' -H "x-api-key: secret" \
  "http://$(docker port "$id" 10006/tcp | head -n 1)/")
case "$key" in key: | key:-) echo "ok: api-key does not send the key to the upstream" ;; *) fail "the upstream saw '$key'" ;; esac
docker logs "$id" 2>&1 | grep -q "\[info\]\[dynamic_modules\].*api-key: denied a request" || fail "the log is missing"
echo "ok: filters write to Envoy's log"
expect_result "state is kept until the response" "200 count-2" 10001
expect_result "response headers are read" "200 3:one:true [one][two]" 10003 -H "x-probe: response-read"
expect_result "adding a value keeps the others in the response" "200 3:one:true [one][two][three]" 10003 \
  -H "x-probe: response-add"
expect_result "all response headers are listed" "200 [x-up=one][x-up=two][x-upstream-key=key:]" 10003 -H "x-probe: response-list"
expect_result "removing deletes all values of a response header" "200 missing" 10003 -H "x-probe: response-remove"
status=0
curl -sS -m 10 -o /dev/null -H "x-probe: response-trap" "http://$(docker port "$id" 10003/tcp | head -n 1)/" 2>/dev/null || status=$?
[ "$status" = 52 ] || fail "a trap in a response hook: curl exited with $status, want 52 (no response)"
echo "ok: a trap in a response hook resets the stream"
expect_result "the filter works for the next request" "200 3:one:true [one][two]" 10003 -H "x-probe: response-read"
expect "a trap returns a 500 and does not reach the upstream" "500 " 10002
expect "a trap on a request with a body returns a 500" "500 " 10002 -d body
expect "a filter is created" "200 " 10004
expect "a trap while a filter is created returns a 500" "500 " 10004
expect "the config still works after that trap" "200 " 10004
expect "other filters in the module keep working" "200 count-1" 10001
expect "other modules keep working" "200 hello" 10000

docker logs "$id" 2>&1 | grep -q "Blood trapped in request_headers" || fail "the trap was not logged"
docker logs "$id" 2>&1 | grep -q "Blood trapped in response_headers" || fail "the trap in response_headers was not logged"
docker logs "$id" 2>&1 | grep -q "Blood trapped in filter_new" || fail "the trap in filter_new was not logged"
echo "ok: the traps are logged"

# validate SED_SCRIPT: checks the Envoy config after changing it.
validate() {
  docker run --rm --entrypoint sh "$image" -c \
    "sed '$1' /etc/envoy/envoy.yaml > /tmp/envoy.yaml && envoy --mode validate -c /tmp/envoy.yaml" >/dev/null 2>&1
}

validate "" || fail "the unmodified config was rejected"
if validate "s/filter_name: hello/filter_name: unknown/"; then fail "an unknown filter name was accepted"; fi
echo "ok: an unknown filter name rejects the config"
if validate 's/value: hello }/value: "" }/'; then fail "an empty filter config was accepted"; fi
echo "ok: a filter config that the filter refuses rejects the config"

echo "PASS"

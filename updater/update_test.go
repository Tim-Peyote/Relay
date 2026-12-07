package main

import (
	"archive/tar"
	"archive/zip"
	"bytes"
	"compress/gzip"
	"context"
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

type roundtrip func(*http.Request) (*http.Response, error)

func (f roundtrip) RoundTrip(r *http.Request) (*http.Response, error) { return f(r) }
func response(b []byte) *http.Response {
	return &http.Response{StatusCode: 200, Body: io.NopCloser(bytes.NewReader(b))}
}
func sandbox(t *testing.T, platform string) {
	t.Helper()
	cwd, _ := os.Getwd()
	dir := t.TempDir()
	if e := os.Chdir(dir); e != nil {
		t.Fatal(e)
	}
	oldTarget, oldTag := target, buildTag
	target = platform
	buildTag = "portable-021-alpha.2"
	t.Cleanup(func() { os.Chdir(cwd); target = oldTarget; buildTag = oldTag })
}

const offered = "portable-021-alpha.3"

func fixture(t *testing.T, platform, program string) []byte {
	t.Helper()
	var b bytes.Buffer
	contents := map[string]string{"relay": program, "relay-update": "helper", "release.id": offered + " " + platform, "text.atlas": "font", "factory/cues-v2.pcm": "cues", "projects/session-01.rly": "replace", "presets/07/user.rps": "replace", "samples/user.wav": "replace", "templates/user.rlt": "replace", "recordings/take.wav": "replace", "settings.pref": "replace", "theme.pref": "replace"}
	if platform == "brick" {
		w := zip.NewWriter(&b)
		for n, s := range contents {
			f, e := w.Create("Relay/" + n)
			if e != nil {
				t.Fatal(e)
			}
			io.WriteString(f, s)
		}
		w.Close()
	} else {
		gz := gzip.NewWriter(&b)
		w := tar.NewWriter(gz)
		for n, s := range contents {
			w.WriteHeader(&tar.Header{Name: "Relay/" + n, Mode: 0755, Size: int64(len(s)), Typeflag: tar.TypeReg})
			io.WriteString(w, s)
		}
		w.Close()
		gz.Close()
	}
	return b.Bytes()
}
func TestUpdateTransaction(t *testing.T) {
	for _, platform := range []string{"brick", "banana", "arm64", "armhf"} {
		t.Run(platform, func(t *testing.T) {
			sandbox(t, platform)
			for _, n := range []string{"projects/session-01.rly", "presets/07/user.rps", "samples/user.wav", "templates/user.rlt", "recordings/take.wav", "settings.pref", "theme.pref"} {
				os.MkdirAll(filepath.Dir(n), 0755)
				os.WriteFile(n, []byte("mine"), 0644)
			}
			program := "#!/bin/sh\nprintf R >&3\nexit 0\n"
			files := fixture(t, platform, program)
			digest := fmt.Sprintf("sha256:%x", sha256.Sum256(files))
			release := release{Tag: offered, Prerelease: true, Assets: []asset{{"Relay-021-alpha3-" + suffixes[platform], digest, int64(len(files))}}}
			data, _ := json.Marshal([]any{release})
			downloads := 0
			damaged := false
			c := &http.Client{Transport: roundtrip(func(r *http.Request) (*http.Response, error) {
				if r.URL.Host == "api.github.com" {
					return response(data), nil
				}
				downloads++
				if damaged {
					return response(files[:len(files)-1]), nil
				}
				return response(files), nil
			})}
			checkOnly, e := latest(context.Background(), c, buildTag, target)
			if e != nil || checkOnly.tag != offered || downloads != 0 {
				t.Fatal("check must not fetch archive", e)
			}
			if install(context.Background(), c, offered, digest) != 17 || downloads != 0 {
				t.Fatal("no approval record")
			}
			writeState("offer", offered+" "+digest+" "+target)
			if install(context.Background(), c, offered, "wrong") != 17 || downloads != 0 {
				t.Fatal("changed approval")
			}
			damaged = true
			if install(context.Background(), c, offered, digest) != 12 || readTag("pending") != "" {
				t.Fatal("partial download activated")
			}
			damaged = false
			if install(context.Background(), c, offered, digest) != 10 || readTag("pending") != offered || readTag("active") != "" {
				t.Fatal("staging failed")
			}
			if launch(nil) != 0 || readTag("active") != offered {
				t.Fatal("candidate did not acknowledge")
			}
			for _, n := range []string{"projects/session-01.rly", "presets/07/user.rps", "samples/user.wav", "templates/user.rlt", "recordings/take.wav", "settings.pref", "theme.pref"} {
				b, e := os.ReadFile(n)
				if e != nil || string(b) != "mine" {
					t.Fatalf("user data changed: %s", n)
				}
				if _, e = os.Stat(filepath.Join(store, offered, n)); !os.IsNotExist(e) {
					t.Fatal("user asset installed", n)
				}
			}
		})
	}
}
func TestFailedBootFallsBack(t *testing.T) {
	sandbox(t, "brick")
	os.MkdirAll(filepath.Join(store, offered, "factory"), 0700)
	for n, data := range map[string]string{"factory/cues-v2.pcm": "cues", "release.id": offered + " brick", "relay-update": "helper", "text.atlas": "font", "relay": "#!/bin/sh\nexit 2\n"} {
		os.WriteFile(filepath.Join(store, offered, n), []byte(data), 0755)
	}
	writeState("pending", offered)
	os.WriteFile("relay", []byte("#!/bin/sh\nprintf R >&3\nexit 0\n"), 0755)
	if launch(nil) != 2 || readTag("active") != "" || launch(nil) != 0 {
		t.Fatal("fallback failed")
	}
}
func TestVersionAndPackageSelection(t *testing.T) {
	a := asset{"Relay-021-alpha3-Linux-armhf.tar.gz", "sha256:" + strings.Repeat("a", 64), 42}
	rows := []release{{Tag: offered, Prerelease: true, Assets: []asset{a}}}
	for _, opts := range [][2]string{{"build-020", "armhf"}, {"portable-021-alpha.4", "armhf"}, {"portable-021-alpha.2", "arm64"}} {
		o, e := selectRelease(rows, opts[0], opts[1])
		if e != nil || o.tag != "" {
			t.Fatal(opts)
		}
	}
}

func TestTransferSnapshots(t *testing.T) {
	sandbox(t, "banana")
	t.Setenv("RELAY_PROGRESS", "1")
	if err := os.MkdirAll(store, 0700); err != nil {
		t.Fatal(err)
	}
	archive := fixture(t, target, "program")
	o := offer{tag: offered, asset: asset{"Relay-021-alpha3-" + suffixes[target], fmt.Sprintf("sha256:%x", sha256.Sum256(archive)), int64(len(archive))}}
	client := &http.Client{Transport: roundtrip(func(*http.Request) (*http.Response, error) { return response(archive), nil })}
	r, w, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	saved := os.Stdout
	os.Stdout = w
	err = stage(context.Background(), client, o, target)
	os.Stdout = saved
	w.Close()
	defer r.Close()
	if err != nil {
		t.Fatal(err)
	}
	var phases []int
	for {
		var phase int
		var done, total int64
		if _, err = fmt.Fscan(r, &phase, &done, &total); err == io.EOF {
			break
		}
		if err != nil || total != o.asset.Size || done < 0 || done > total || phase >= 2 && done != total {
			t.Fatalf("invalid progress %d %d %d: %v", phase, done, total, err)
		}
		if len(phases) == 0 || phases[len(phases)-1] != phase {
			phases = append(phases, phase)
		}
	}
	if fmt.Sprint(phases) != "[1 2 3 4]" || readTag("pending") != offered {
		t.Fatalf("phases %v, pending %q", phases, readTag("pending"))
	}
}

func TestConfirmedUpdateBecomesOnlyRuntime(t *testing.T) {
	sandbox(t, "banana")
	old := "portable-021-alpha.2"
	stage := filepath.Join(store, offered)
	os.MkdirAll(filepath.Join(stage, "factory"), 0755)
	for name, data := range map[string]string{
		"relay": "new app", "relay-update": "new helper", "release.id": offered + " banana", "text.atlas": "new atlas", "factory/cues-v2.pcm": "new cues",
	} {
		if err := os.WriteFile(filepath.Join(stage, name), []byte(data), 0755); err != nil {
			t.Fatal(err)
		}
	}
	os.WriteFile("release.id", []byte(old+" banana"), 0644)
	os.WriteFile("relay-update", []byte("old helper"), 0755)
	os.WriteFile("theme.pref", []byte("2\n"), 0644)
	writeState("active", offered)
	abs, _ := filepath.Abs(stage)
	t.Setenv("RELAY_RUNTIME", abs)
	buildTag = offered
	// An unrelated object blocks publication. The confirmed stage stays usable.
	os.WriteFile("factory", []byte("keep"), 0644)
	if err := consolidate(); err == nil || readTag("active") != offered || !validRuntime(offered) {
		t.Fatal("interrupted promotion lost the confirmed runtime", err)
	}
	if b, _ := os.ReadFile("relay-update"); string(b) != "old helper" {
		t.Fatal("premature launcher replacement")
	}
	os.Remove("factory")
	os.MkdirAll(filepath.Join(store, old), 0755)
	os.MkdirAll(filepath.Join(store, "work-orphan"), 0700)
	if err := consolidate(); err != nil {
		t.Fatal(err)
	}
	for _, n := range []string{"active", offered, old, "work-orphan"} {
		if _, err := os.Stat(filepath.Join(store, n)); !os.IsNotExist(err) {
			t.Fatal("leftover", n, err)
		}
	}
	for name, want := range map[string]string{"release.id": offered + " banana", "relay-update": "new helper", "factory/cues-v2.pcm": "new cues", "theme.pref": "2\n"} {
		data, err := os.ReadFile(name)
		if err != nil || string(data) != want {
			t.Fatal(name, err)
		}
	}
	if err := consolidate(); err != nil {
		t.Fatal("retry", err)
	}
	writeState("pending", "portable-021-alpha.4")
	if usablePending() != "" || readTag("pending") != "" {
		t.Fatal("missing staged package reported as ready")
	}
}

package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"os/signal"
	"path/filepath"
	"strings"
	"syscall"
)

func validRuntime(tag string) bool {
	if _, ok := parseTag(tag); !ok {
		return false
	}
	dir := filepath.Join(store, tag)
	id, e := os.ReadFile(filepath.Join(dir, "release.id"))
	if e != nil || strings.TrimSpace(string(id)) != tag+" "+target {
		return false
	}
	for _, name := range []string{"relay", "relay-update", "text.atlas", "factory/cues-v2.pcm"} {
		s, e := os.Stat(filepath.Join(dir, name))
		if e != nil || !s.Mode().IsRegular() {
			return false
		}
	}
	return true
}
func chooseRuntime() (string, bool) {
	base, _ := parseTag(buildTag)
	active := readTag("active")
	a, _ := parseTag(active)
	if !a.newer(base) || !validRuntime(active) {
		if active != "" {
			_ = os.Remove(filepath.Join(store, "active"))
		}
		active = ""
		a = base
	}
	pending := usablePending()
	p, _ := parseTag(pending)
	if p.newer(a) {
		if e := os.Rename(filepath.Join(store, "pending"), filepath.Join(store, "trying")); e == nil {
			if e = syncDir(store); e == nil {
				return pending, true
			}
		}
	}
	return active, false
}
func cleanup(keep string) {
	entries, _ := os.ReadDir(store)
	for _, entry := range entries {
		name := entry.Name()
		_, isVersion := parseTag(name)
		if name != keep && name != readTag("pending") && name != readTag("active") && (isVersion || strings.HasPrefix(name, "work-") || strings.HasPrefix(name, "state-")) {
			if e := os.RemoveAll(filepath.Join(store, name)); e != nil {
				fmt.Fprintln(os.Stderr, e)
			}
		}
	}
}
func launch(args []string) int {
	instance, e := lock("instance.lock")
	if e != nil {
		if errors.Is(e, syscall.EROFS) || errors.Is(e, syscall.EACCES) || errors.Is(e, syscall.ENOSPC) {
			// A read-only installation can still launch the previously accepted runtime.
			d := "."
			tag := readTag("active")
			a, _ := parseTag(tag)
			b, _ := parseTag(buildTag)
			if a.newer(b) && validRuntime(tag) {
				d = filepath.Join(store, tag)
			}
			abs, err := filepath.Abs(d)
			if err == nil {
				exe := filepath.Join(abs, "relay")
				err = syscall.Exec(exe, append([]string{exe}, args...), append(os.Environ(), "RELAY_RUNTIME="+abs))
			}
			fmt.Fprintln(os.Stderr, err)
		} else {
			fmt.Fprintln(os.Stderr, e)
		}
		return 1
	}
	defer instance.Close()
	active := ""
	candidate := false
	// An installer from the last session may still be finishing a download.
	if install, e := lock("install.lock"); e == nil {
		active, candidate = chooseRuntime()
		cleanup(active)
		install.Close()
	} else {
		a := readTag("active")
		av, _ := parseTag(a)
		bv, _ := parseTag(buildTag)
		if av.newer(bv) && validRuntime(a) {
			active = a
		}
	}
	dir := "."
	if active != "" {
		dir = filepath.Join(store, active)
	}
	abs, e := filepath.Abs(dir)
	if e != nil {
		return 1
	}
	r, w, e := os.Pipe()
	if e != nil {
		return 1
	}
	defer r.Close()
	cmd := exec.Command(filepath.Join(abs, "relay"), args...)
	cmd.Env = append(os.Environ(), "RELAY_RUNTIME="+abs, "RELAY_READY_FD=3")
	cmd.ExtraFiles = []*os.File{w}
	cmd.Stdin = os.Stdin
	cmd.Stdout = os.Stdout
	cmd.Stderr = os.Stderr
	if e = cmd.Start(); e != nil {
		w.Close()
		fmt.Fprintln(os.Stderr, e)
		return 1
	}
	w.Close()
	sigs := make(chan os.Signal, 1)
	stop := make(chan struct{})
	signal.Notify(sigs, os.Interrupt, syscall.SIGTERM)
	go func() {
		select {
		case s := <-sigs:
			cmd.Process.Signal(s)
		case <-stop:
		}
	}()
	acknowledged := make(chan bool, 1)
	go func() {
		var b [1]byte
		_, e := io.ReadFull(r, b[:])
		ok := e == nil && b[0] == 'R'
		if ok && candidate {
			if e = writeState("active", active); e != nil {
				fmt.Fprintln(os.Stderr, e)
			} else {
				os.Remove(filepath.Join(store, "trying"))
				syncDir(store)
			}
		}
		acknowledged <- ok
	}()
	e = cmd.Wait()
	close(stop)
	signal.Stop(sigs)
	ready := <-acknowledged
	if !ready && active != "" {
		fmt.Fprintln(os.Stderr, "Relay did not signal readiness", active)
	}
	if e != nil {
		fmt.Fprintln(os.Stderr, e)
		var exit *exec.ExitError
		if errors.As(e, &exit) && exit.ExitCode() > 0 {
			return exit.ExitCode()
		}
		return 1
	}
	return 0
}
func main() {
	if len(os.Args) < 2 {
		return
	}
	switch os.Args[1] {
	case "launch":
		os.Exit(launch(os.Args[2:]))
	case "check":
		os.Exit(check(len(os.Args) > 2 && os.Args[2] == "auto"))
	case "install":
		if len(os.Args) != 4 {
			os.Exit(17)
		}
		os.Exit(install(context.Background(), client(), os.Args[2], os.Args[3]))
	case "finalize":
		if err := consolidate(); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
	case "identity":
		fmt.Println(buildTag, target)
	default:
		os.Exit(2)
	}
}

package main

import (
	"context"
	"fmt"
	"net/http"
	"net/url"
	"strings"
	"testing"
)

func TestReleaseLookupWhenGitHubLimitsRequests(t *testing.T) {
	for _, tc := range []struct {
		name, current, want   string
		status                int
		badSum, missingLength bool
	}{
		{"preview", "portable-021-alpha.10", "portable-021-alpha.17", 403, false, false},
		{"stable", "build-019", "build-020", 429, false, false},
		{"current preview", "portable-021-alpha.17", "", 403, false, false},
		{"bad checksum", "portable-021-alpha.10", "error", 403, true, false},
		{"missing length", "portable-021-alpha.10", "error", 403, false, true},
	} {
		t.Run(tc.name, func(t *testing.T) {
			stable := strings.HasPrefix(tc.current, "build-")
			tag := "portable-021-alpha.17"
			if stable {
				tag = "build-020"
			}
			version, _ := parseTag(tag)
			name := assetName(version, "brick")
			sum := strings.Repeat("a", 64)
			if tc.badSum {
				sum = "broken"
			}
			c := &http.Client{Transport: roundtrip(func(r *http.Request) (*http.Response, error) {
				switch {
				case r.URL.Host == "api.github.com":
					resp := response(nil)
					resp.StatusCode = tc.status
					return resp, nil
				case r.URL.String() == releasePage+".atom":
					return response([]byte(fmt.Sprintf(`<feed xmlns="http://www.w3.org/2005/Atom"><entry><link rel="alternate" href="%s/tag/%s"/></entry><entry><link rel="alternate" href="https://example.com/releases/tag/build-999"/></entry></feed>`, releasePage, tag))), nil
				case r.URL.String() == releasePage+"/latest" && r.Method == http.MethodHead:
					resp := response(nil)
					u, _ := url.Parse(releasePage + "/tag/" + tag)
					resp.Request = &http.Request{URL: u}
					return resp, nil
				case r.URL.String() == downloadBase+tag+"/SHA256SUMS.txt":
					return response([]byte(sum + "  " + name + "\n")), nil
				case r.URL.String() == downloadBase+tag+"/"+name && r.Method == http.MethodHead:
					resp := response(nil)
					resp.ContentLength = 12500
					if tc.missingLength {
						resp.ContentLength = -1
					}
					return resp, nil
				default:
					t.Fatalf("unexpected request %s %s", r.Method, r.URL)
					return nil, nil
				}
			})}
			o, e := latest(context.Background(), c, tc.current, "brick")
			if tc.want == "error" {
				if e == nil {
					t.Fatal("accepted unverifiable package")
				}
				return
			}
			if e != nil || o.tag != tc.want {
				t.Fatalf("offer %v, error %v", o, e)
			}
			if o.tag != "" && (o.asset.Name != name || o.asset.Size != 12500 || o.asset.Digest != "sha256:"+sum) {
				t.Fatalf("wrong package metadata: %v", o)
			}
		})
	}
}

// contributor: zenobiatranoss
package main

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"strings"
)

func main() {
	out, err := exec.Command("echo", "hello", "world").Output()
	fmt.Printf("%q %v\n", string(out), err)

	out, err = exec.Command("sh", "-c", "echo out; echo err 1>&2").CombinedOutput()
	fmt.Printf("%q %v\n", string(out), err)

	err = exec.Command("sh", "-c", "echo bad 1>&2; exit 3").Run()
	fmt.Printf("%v\n", err)
	var ee *exec.ExitError
	if errors.As(err, &ee) {
		fmt.Printf("code=%d stderr=%q\n", ee.ExitCode(), string(ee.Stderr))
	}

	_, err = exec.Command("sh", "-c", "echo oops 1>&2; exit 4").Output()
	fmt.Printf("%v\n", err)
	if errors.As(err, &ee) {
		fmt.Printf("code=%d stderr=%q\n", ee.ExitCode(), string(ee.Stderr))
	}

	cmd := exec.Command("sh", "-c", "cat")
	cmd.Stdin = strings.NewReader("piped\n")
	var buf bytes.Buffer
	cmd.Stdout = &buf
	err = cmd.Run()
	fmt.Printf("%q %v\n", buf.String(), err)

	var sb strings.Builder
	cmd = exec.Command("echo", "builder")
	cmd.Stdout = &sb
	cmd.Stderr = &sb
	fmt.Printf("%v %q\n", cmd.Run(), sb.String())

	cmd = exec.Command("echo", "started")
	fmt.Printf("start %v\n", cmd.Start())
	fmt.Printf("start again %v\n", cmd.Start())
	fmt.Printf("wait %v\n", cmd.Wait())
	fmt.Printf("wait again %v\n", cmd.Wait())

	cmd = exec.Command("true")
	fmt.Printf("wait first %v\n", cmd.Wait())

	p, err := exec.LookPath("sh")
	fmt.Printf("%v %v\n", len(p) > 0 && strings.HasSuffix(p, "sh"), err)
	_, err = exec.LookPath("definitely-not-a-real-binary-xyz")
	fmt.Printf("%v %v\n", errors.Is(err, exec.ErrNotFound), err != nil)

	cmd = exec.Command("pwd")
	cmd.Dir = "/tmp"
	out, err = cmd.Output()
	fmt.Printf("%q %v\n", string(out), err)

	cmd = exec.Command("sh", "-c", "echo $FOO")
	cmd.Env = append(os.Environ(), "FOO=bar")
	out, err = cmd.Output()
	fmt.Printf("%q %v\n", string(out), err)

	cmd = exec.Command("echo", "a", "b")
	fmt.Printf("%q\n", cmd.String())
	fmt.Printf("%d %s %s %s\n", len(cmd.Args), cmd.Args[0], cmd.Args[1],
		cmd.Args[2])
	fmt.Printf("%v\n", cmd.Err)

	cmd = exec.Command("")
	fmt.Printf("%v %q %q\n", cmd.Err, cmd.String(), cmd.Path)
	fmt.Printf("%v\n", cmd.Run())
	fmt.Printf("%v\n", cmd.Err)
	fmt.Printf("%v\n", cmd.Wait())

	cmd = exec.Command(".")
	fmt.Printf("%v\n", cmd.Err)

	cmd = exec.Command("sh", "-c", "kill -TERM $$")
	err = cmd.Run()
	fmt.Printf("%v\n", err)
	if errors.As(err, &ee) {
		fmt.Printf("code=%d\n", ee.ExitCode())
	}

	cmd = exec.Command("true")
	cmd.Stdout = os.Stdout
	_, err = cmd.Output()
	fmt.Printf("%v\n", err)

	cmd = exec.Command("true")
	cmd.Stderr = os.Stderr
	_, err = cmd.CombinedOutput()
	fmt.Printf("%v\n", err)

	cmd = exec.Command("echo", "orig")
	cmd.Args = []string{"echo", "changed"}
	out, err = cmd.Output()
	fmt.Printf("%q %v\n", string(out), err)
	fmt.Printf("%q\n", cmd.String())

	cmd = exec.Command("echo", "x")
	cmd.Path = "/bin/echo"
	out, err = cmd.Output()
	fmt.Printf("%q %v\n", string(out), err)

	err = exec.Command("definitely-not-a-real-binary-xyz").Run()
	fmt.Printf("%v %v\n", errors.Is(err, exec.ErrNotFound), err != nil)
}

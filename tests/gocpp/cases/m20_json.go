// contributor: zenobiatranoss
package main

import (
	"encoding/json"
	"fmt"
)

type Address struct {
	City string `json:"city"`
	Zip  string `json:"zip,omitempty"`
}

type Person struct {
	Name    string            `json:"name"`
	Age     int               `json:"age,omitempty"`
	Skip    string            `json:"-"`
	Address Address           `json:"addr"`
	Tags    []string          `json:"tags,omitempty"`
	Meta    map[string]string `json:"meta,omitempty"`
	Ptr     *int              `json:"ptr,omitempty"`
	Quoted  int               `json:"quoted,string"`
	Raw     []byte            `json:"raw"`
	Any     any               `json:"any"`
}

type Base struct {
	ID int `json:"id"`
}

type Extra struct {
	Note string `json:"note"`
}

type Employee struct {
	Base
	*Extra
	Name string `json:"name"`
}

type Duplicate struct {
	A int `json:"x"`
	B int `json:"x"`
}

type Box[T any] struct {
	Value T   `json:"value"`
	Items []T `json:"items,omitempty"`
}

type Score int

func main() {
	n := 7
	p := Person{
		Name:    "Ada",
		Age:     36,
		Skip:    "hidden",
		Address: Address{City: "London"},
		Tags:    []string{"math", "code"},
		Meta:    map[string]string{"role": "engineer"},
		Ptr:     &n,
		Quoted:  42,
		Raw:     []byte("hi"),
		Any:     []any{1, "two", true, nil},
	}
	b, err := json.Marshal(p)
	fmt.Printf("%s %v\n", b, err)

	var q Person
	err = json.Unmarshal(b, &q)
	fmt.Println(err)
	fmt.Println(q.Name, q.Age, q.Address.City, q.Tags, q.Meta["role"], *q.Ptr, q.Quoted, string(q.Raw))

	// tags, omission, and case-insensitive matching
	var r Person
	err = json.Unmarshal([]byte(`{"NAME":"Bob","Addr":{"CITY":"Paris"},"skip":"x"}`), &r)
	fmt.Println(err, r.Name, r.Address.City, r.Skip)

	// ,string decoding and its diagnostics
	for _, in := range []string{
		`{"quoted":"9"}`,
		`{"quoted":9}`,
		`{"quoted":"x"}`,
		`{"quoted":null}`,
	} {
		var v Person
		e := json.Unmarshal([]byte(in), &v)
		fmt.Printf("%-18s -> %d %v\n", in, v.Quoted, e)
	}

	// embedded value and pointer flattening
	e := Employee{Base: Base{ID: 3}, Extra: &Extra{Note: "n"}, Name: "E"}
	eb, _ := json.Marshal(e)
	fmt.Printf("%s\n", eb)
	var e2 Employee
	_ = json.Unmarshal([]byte(`{"id":4,"note":"m","name":"F"}`), &e2)
	fmt.Println(e2.ID, e2.Extra != nil, e2.Note, e2.Name)
	var e3 Employee
	_ = json.Unmarshal([]byte(`{"name":"G"}`), &e3)
	fmt.Println(e3.Extra != nil)

	// duplicate json names are dropped
	db, _ := json.Marshal(Duplicate{A: 1, B: 2})
	fmt.Printf("%s\n", db)

	// generics
	gb, _ := json.Marshal(Box[Address]{Value: Address{City: "Rome"}, Items: []Address{{City: "Oslo"}}})
	fmt.Printf("%s\n", gb)
	var gb2 Box[Address]
	err = json.Unmarshal([]byte(`{"value":{"city":"Kyiv"},"items":[{"city":"Bern"}]}`), &gb2)
	fmt.Println(err, gb2.Value.City, gb2.Items[0].City)

	// indentation
	ib, err := json.MarshalIndent(Address{City: "X"}, ">", "\t")
	fmt.Printf("%s %v\n", ib, err)

	// nil and empty containers
	var nilPtr *int
	nb, _ := json.Marshal(nilPtr)
	fmt.Printf("%s\n", nb)
	var nilSlice []int
	nsb, _ := json.Marshal(nilSlice)
	fmt.Printf("%s\n", nsb)
	empty := []int{}
	eb2, _ := json.Marshal(empty)
	fmt.Printf("%s\n", eb2)

	// null into containers and pointers
	var np *int
	_ = json.Unmarshal([]byte(`null`), &np)
	fmt.Println(np == nil)
	var ns []int
	_ = json.Unmarshal([]byte(`null`), &ns)
	fmt.Println(ns == nil)

	// arrays
	var arr [3]int
	err = json.Unmarshal([]byte(`[1,2]`), &arr)
	fmt.Println(err, arr)

	// any round trip
	var av any
	err = json.Unmarshal([]byte(`{"n":1,"b":[true,null],"s":"t"}`), &av)
	fmt.Println(err)
	ab, _ := json.Marshal(av)
	fmt.Printf("%s\n", ab)

	// diagnostics
	var i int
	fmt.Println(json.Unmarshal([]byte(`"x"`), &i))
	var sl []int
	fmt.Println(json.Unmarshal([]byte(`{"a":1}`), &sl))
	_, eu := json.Marshal(make(chan int))
	fmt.Println(eu)
	_, ef := json.Marshal(func() {})
	fmt.Println(ef)
	fmt.Println(json.Unmarshal([]byte(`tru`), &av))
	fmt.Println(json.Unmarshal([]byte(`{"a":1,}`), &av))
	fmt.Println(json.Unmarshal([]byte(`1e999`), &av))

	// validity
	fmt.Println(json.Valid([]byte(`{"a":1}`)), json.Valid([]byte(`{`)))
}

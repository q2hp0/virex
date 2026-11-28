// contributor: zenobiatranoss
package main

import "fmt"

type Node struct {
	Name     string
	Children []Node
}

type List struct {
	Value int
	Next  *List
}

type Tree struct {
	Label string
	Kids  []*Tree
	Meta  map[string]int
}

func countNodes(n Node) int {
	total := 1
	for _, child := range n.Children {
		total += countNodes(child)
	}
	return total
}

func sumList(l *List) int {
	if l == nil {
		return 0
	}
	return l.Value + sumList(l.Next)
}

func walk(t *Tree) int {
	if t == nil {
		return 0
	}
	total := t.Meta["weight"]
	for _, kid := range t.Kids {
		total += walk(kid)
	}
	return total
}

func main() {
	tree := Node{Name: "root", Children: []Node{
		{Name: "a", Children: []Node{{Name: "a1"}, {Name: "a2"}}},
		{Name: "b"},
		{Name: "c", Children: []Node{{Name: "c1"}}},
	}}
	fmt.Println(tree)
	fmt.Println("nodes", countNodes(tree))

	list := &List{Value: 1, Next: &List{Value: 2, Next: &List{Value: 3}}}
	fmt.Println("sum", sumList(list))

	root := &Tree{Label: "root", Meta: map[string]int{"weight": 5}, Kids: []*Tree{
		{Label: "left", Meta: map[string]int{"weight": 2}},
		{Label: "right", Meta: map[string]int{"weight": 3}, Kids: []*Tree{
			{Label: "leaf", Meta: map[string]int{"weight": 7}},
		}},
	}}
	fmt.Println("walk", walk(root))
}

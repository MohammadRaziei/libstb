"""libstb.Color: the named colours are read-only class attributes."""

import pytest

import libstb as stb

NAMES = ["black", "white", "red", "green", "lime", "blue", "yellow", "cyan", "magenta", "silver", "gray", "maroon",
         "olive", "purple", "teal", "navy", "orange", "pink", "brown", "transparent"]


@pytest.mark.parametrize("name", NAMES)
def test_a_named_colour_is_an_attribute_and_equals_the_css_name(name):
    colour = getattr(stb.Color, name)
    assert isinstance(colour, stb.Color)
    assert colour == stb.Color(name)


def test_the_values_of_a_few_named_colours():
    assert tuple(stb.Color.red) == (255, 0, 0, 255)
    assert tuple(stb.Color.green) == (0, 128, 0, 255)   # CSS green; lime is (0, 255, 0)
    assert tuple(stb.Color.lime) == (0, 255, 0, 255)
    assert tuple(stb.Color.transparent) == (0, 0, 0, 0)
    assert stb.Color.white.value() == 0xFFFFFFFF


@pytest.mark.parametrize("name", NAMES)
def test_a_named_colour_has_no_parentheses_and_cannot_be_set(name):
    with pytest.raises(TypeError):
        getattr(stb.Color, name)()          # a Color is not callable: the old Color.red() form is gone
    with pytest.raises(AttributeError):
        setattr(stb.Color, name, stb.Color(1, 2, 3))   # read-only


def test_each_read_is_a_new_colour_so_changing_one_changes_nothing_else():
    first = stb.Color.red
    first.r = 0
    assert tuple(first) == (0, 0, 0, 255)
    assert tuple(stb.Color.red) == (255, 0, 0, 255)
    assert stb.Color.red is not stb.Color.red


def test_a_named_colour_is_accepted_wherever_a_colour_is():
    import numpy as np
    base = stb.Image(np.zeros((2, 2, 4), np.uint8))
    assert set(map(tuple, base.fill(stb.Color.orange).numpy().reshape(-1, 4))) == {(255, 165, 0, 255)}


def test_a_bad_string_is_an_InvalidColorError_which_is_a_ValueError():
    with pytest.raises(stb.InvalidColorError):
        stb.Color("not a colour")
    assert issubclass(stb.InvalidColorError, ValueError)

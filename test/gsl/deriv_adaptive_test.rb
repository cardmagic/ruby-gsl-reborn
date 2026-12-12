require 'test_helper'

class DerivAdaptiveTest < GSL::TestCase
  def setup
    omit 'GSL 2.9 adaptive differentiation is required' unless gsl_version_at_least?(2, 9)
    @params = GSL::Deriv.default_parameters(1, 4)
    @exp = GSL::Function.alloc { |x| Math.exp(x) }
  end

  def test_parameter_defaults_and_setters
    assert_equal 1, @params.deriv_order
    assert_equal 4, @params.method_order
    assert_equal GSL::Deriv::STENCIL_CENTRAL, @params.stencil_type
    assert_equal GSL::Deriv::FILTER_NONE, @params.filter
    assert_equal GSL::Deriv::STEP_ABSOLUTE, @params.step_policy
    assert_equal 2, @params.romberg_terms
    assert_operator @params.nstep, :>=, @params.romberg_terms + 2
    assert_operator @params.min_step, :>, 0.0
    assert_operator @params.max_step, :>, @params.min_step
    assert_nil @params.scales

    @params.stencil_type = GSL::Deriv::STENCIL_FORWARD
    @params.step_policy = GSL::Deriv::STEP_RELATIVE
    @params.filter = GSL::Deriv::FILTER_NONE
    scales = GSL::Vector.alloc([1.0, 2.0])
    @params.scales = scales
    assert_equal GSL::Deriv::STENCIL_FORWARD, @params.stencil_type
    assert_equal GSL::Deriv::STEP_RELATIVE, @params.step_policy
    assert_equal scales, @params.scales
    @params.scales = nil
    @params.stencil_type = GSL::Deriv::STENCIL_CENTRAL
    @params.step_policy = GSL::Deriv::STEP_ABSOLUTE

    assert_raise(ArgumentError) { GSL::Deriv.default_parameters(0, 2) }
    assert_raise(ArgumentError) { GSL::Deriv.default_parameters(1, GSL::Deriv::MAX_METHOD_ORDER + 1) }
    assert_raise(ArgumentError) { @params.stencil_type = 9 }
    assert_raise(ArgumentError) { @params.step_policy = -1 }
  end

  def test_fixed_and_adaptive_scalar_and_vector
    result, err, neval = GSL::Deriv.fixed(@params, @exp, 1.0, 1e-4)
    assert_in_delta Math::E, result, 1e-6
    assert_operator err, :>=, 0.0
    assert_operator neval, :>, 0

    result, err, step, neval = GSL::Deriv.adaptive(@params, @exp, 1.0)
    assert_in_delta Math::E, result, 1e-8
    assert_operator err, :>=, 0.0
    assert_operator step.abs, :>, 0.0
    assert_operator neval, :>, 0

    xs = GSL::Vector.alloc([0.0, 1.0])
    values, errors, neval = GSL::Deriv.fixed_v(@params, @exp, xs, 1e-4)
    assert_in_delta 1.0, values[0], 1e-6
    assert_in_delta Math::E, values[1], 1e-6
    assert_equal 2, errors.size
    assert_operator neval, :>, 0

    values, errors, steps, neval = GSL::Deriv.adaptive_v(@params, @exp, xs)
    assert_in_delta 1.0, values[0], 1e-8
    assert_in_delta Math::E, values[1], 1e-8
    assert_equal 2, steps.size
    assert_operator neval, :>, 0

    central = GSL::Deriv.central(@exp, 1.0, 1e-4)
    assert_in_delta Math::E, central[0], 1e-4
  end

  def test_directional_gradient_and_jacobian
    quad = proc { |v| v[0] * v[0] + v[1] * v[1] }
    x = GSL::Vector.alloc([1.0, 2.0])
    direction = GSL::Vector.alloc([1.0, 0.0])
    h = GSL::Vector.alloc([1e-4, 1e-4])

    result, err, neval = GSL::Deriv.directional_fixed(@params, quad, x, direction, 1e-4)
    assert_in_delta 2.0, result, 1e-6
    assert_operator err, :>=, 0.0
    assert_operator neval, :>, 0

    result, _err, step, _neval = GSL::Deriv.directional(@params, quad, x, direction)
    assert_in_delta 2.0, result, 1e-6
    assert_operator step.abs, :>, 0.0

    grad, gerr, neval = GSL::Deriv.gradient_fixed(@params, quad, x, h)
    assert_in_delta 2.0, grad[0], 1e-5
    assert_in_delta 4.0, grad[1], 1e-5
    assert_equal 2, gerr.size
    assert_operator neval, :>, 0

    grad, _gerr, steps, _neval = GSL::Deriv.gradient(@params, quad, x)
    assert_in_delta 2.0, grad[0], 1e-6
    assert_in_delta 4.0, grad[1], 1e-6
    assert_equal 2, steps.size

    @params.step_policy = GSL::Deriv::STEP_USER_SCALE
    @params.scales = GSL::Vector.alloc([1.0, 1.0])
    scaled, = GSL::Deriv.adaptive_v(@params, @exp, x)
    assert_in_delta Math::E, scaled[0], 1e-6
    assert_in_delta Math::E**2, scaled[1], 1e-6
    assert_raise(GSL::ERROR::EBADLEN) do
      GSL::Deriv.adaptive_v(@params, @exp, GSL::Vector.alloc([0.0]))
    end
    @params.step_policy = GSL::Deriv::STEP_ABSOLUTE
    @params.scales = nil

    field = proc { |v| [v[0] * v[0] + v[1], v[0] * v[1]] }
    jac = GSL::Deriv::Jacobian.alloc(@params, 2, 2)
    matrix, merr, neval = jac.fixed(field, x, h)
    assert_in_delta 2.0, matrix[0, 0], 1e-5
    assert_in_delta 1.0, matrix[0, 1], 1e-5
    assert_in_delta 2.0, matrix[1, 0], 1e-5
    assert_in_delta 1.0, matrix[1, 1], 1e-5
    assert_equal 2, merr.size1
    assert_operator neval, :>, 0

    matrix, _merr, mstep, _neval = jac.adaptive(field, x)
    assert_in_delta 2.0, matrix[0, 0], 1e-6
    assert_in_delta 1.0, matrix[0, 1], 1e-6
    assert_in_delta 2.0, matrix[1, 0], 1e-6
    assert_in_delta 1.0, matrix[1, 1], 1e-6
    assert_equal 2, mstep.size2

    assert_raise(ArgumentError) { GSL::Deriv::Jacobian.alloc(@params, 0, 2) }
    assert_raise(TypeError) { GSL::Deriv.directional(@params, Object.new, x, direction) }
  end

  def test_saved_callback_argument_stays_readable
    x = GSL::Vector.alloc([1.0, 2.0])
    saved = nil
    seen = nil
    quad = proc { |v|
      saved ||= v
      seen ||= [v[0], v[1]]
      v[0] * v[0] + v[1] * v[1]
    }
    GSL::Deriv.gradient(@params, quad, x)
    GC.start
    assert_kind_of GSL::Vector, saved
    assert_equal 2, saved.size
    assert_in_delta seen[0], saved[0], 0.0
    assert_in_delta seen[1], saved[1], 0.0

    saved = nil
    seen = nil
    field = proc { |v|
      saved ||= v
      seen ||= [v[0], v[1]]
      [v[0] * v[0], v[1]]
    }
    GSL::Deriv::Jacobian.alloc(@params, 2, 2).fixed(field, x, GSL::Vector.alloc([1e-4, 1e-4]))
    GC.start
    assert_kind_of GSL::Vector, saved
    assert_in_delta seen[0], saved[0], 0.0
    assert_in_delta seen[1], saved[1], 0.0
  end
end

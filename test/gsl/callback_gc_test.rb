require 'test_helper'

class CallbackGcTest < GSL::TestCase
  def with_gc_stress
    previous = GC.stress
    GC.stress = true
    yield
  ensure
    GC.stress = previous
  end

  def test_nmsimplex_iterate_under_gc_stress
    with_gc_stress do
      function = GSL::MultiMin::Function.alloc(lambda { |x|
        (x[0] - 1.0)**2 + (x[1] - 2.0)**2
      }, 2)
      start = GSL::Vector.alloc(0.0, 0.0)
      step = GSL::Vector.alloc(0.5, 0.5)
      solver = GSL::MultiMin::FMinimizer.alloc('nmsimplex', function.n)
      solver.set(function, start, step)

      12.times { solver.iterate }

      assert_kind_of Float, solver.fval
      assert solver.fval < 2.0, "Nelder-Mead fval = #{solver.fval}"
    end
  end

  def test_callback_wrappers_under_gc_stress
    with_gc_stress do
      function = GSL::Function.alloc { |x| x * x }
      assert_in_delta 9.0, function.eval(3.0), 1e-12

      fdf = GSL::Function_fdf.alloc(
        lambda { |x| x * x - 2.0 },
        lambda { |x| 2.0 * x }
      )
      root = GSL::Root::FdfSolver.alloc('newton')
      root.set(fdf, 5.0)
      root.iterate
      assert_in_delta 2.7, root.root, 0.1

      monte = GSL::Monte::Function.alloc(lambda { |x, _dim| x[0] * 2.0 }, 1)
      assert_in_delta 6.0, monte.eval(GSL::Vector.alloc(3.0)), 1e-12

      multifit = GSL::MultiMin::Function_fdf.alloc(
        lambda { |v| v[0] * v[0] },
        lambda { |v, gradient| gradient[0] = 2.0 * v[0] },
        1
      )
      minimizer = GSL::MultiMin::FdfMinimizer.alloc('steepest_descent', 1)
      minimizer.set(multifit, GSL::Vector.alloc(2.0), 0.1, 0.1)
      minimizer.iterate
      assert_kind_of Float, minimizer.f

      multiroot = GSL::MultiRoot::Function.alloc(lambda { |x, f|
        f[0] = x[0] - 3.0
      }, 1)
      residual = multiroot.eval(GSL::Vector.alloc(5.0))
      assert_in_delta 2.0, residual[0], 1e-12

      system = GSL::Odeiv::System.alloc(lambda { |_t, y, dydt|
        dydt[0] = -y[0]
        GSL::SUCCESS
      }, 1)
      assert_equal 1, system.dimension

      solver = GSL::Odeiv::Solver.alloc(
        GSL::Odeiv::Step::RKF45,
        [1e-6, 0.0],
        lambda { |_t, y, dydt|
          dydt[0] = -y[0]
          GSL::SUCCESS
        },
        1
      )
      state = GSL::Vector.alloc(1.0)
      _t, _h, status = solver.apply(0.0, 0.1, 1e-3, state)
      assert_equal GSL::SUCCESS, status

      select_fn = GSL::Ntuple::SelectFn.alloc(lambda { |_row| 1 })
      assert_nil select_fn.params
      value_fn = GSL::Ntuple::ValueFn.alloc(lambda { |_row| 0.0 })
      assert_nil value_fn.params
    end
  end
end
